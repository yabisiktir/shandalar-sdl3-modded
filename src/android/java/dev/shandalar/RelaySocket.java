package dev.shandalar;

import android.util.Base64;
import android.util.Log;

import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.URI;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.SecureRandom;
import java.util.concurrent.Executors;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.RejectedExecutionException;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;

import javax.net.ssl.SSLParameters;
import javax.net.ssl.SSLSocket;
import javax.net.ssl.SSLSocketFactory;

/**
 * The connection to the relay for online duels (platform/online_ws.h): the part
 * of WebSocket (RFC 6455) a client needs, since Android ships none. One thread
 * reads, another writes, so the game never waits on the network.
 */
public final class RelaySocket {
    private static final int LARGEST_MESSAGE = 1 << 20;
    // The first byte of what take() returns.
    private static final byte TEXT = 0, BINARY = 1, CLOSED = 2;
    private static final int CONTINUATION = 0, TEXT_FRAME = 1, BINARY_FRAME = 2, CLOSE = 8, PING = 9, PONG = 10;

    private final LinkedBlockingQueue<byte[]> inbox = new LinkedBlockingQueue<>();
    private final ScheduledExecutorService writer = Executors.newSingleThreadScheduledExecutor();
    private final SecureRandom random = new SecureRandom();
    private final Thread reader;
    private volatile Socket socket;
    private volatile OutputStream out; // set once the handshake is done
    private volatile boolean closed;

    public RelaySocket(String url) {
        reader = new Thread(() -> run(url), "relay");
        reader.setDaemon(true);
        reader.start();
    }

    /** False once the connection is gone. */
    public boolean send(byte[] message) {
        if (closed || out == null) return false;
        return later(() -> frame(BINARY_FRAME, message));
    }

    /** The next arrival, or null. */
    public byte[] take() {
        return inbox.poll();
    }

    public void close() {
        closed = true;
        if (out != null) later(() -> frame(CLOSE, new byte[] {3, (byte) 232})); // 1000, normal
        writer.shutdown();
        try {
            writer.awaitTermination(1, TimeUnit.SECONDS); // what was queued goes out
            // The relay answers the close once it has had all that came before
            // it. Shutting the socket sooner can lose the last messages.
            if (out != null) reader.join(1000);
        } catch (InterruptedException interrupted) {
            Thread.currentThread().interrupt();
        }
        drop();
    }

    private boolean later(Runnable task) {
        try {
            writer.execute(task);
            return true;
        } catch (RejectedExecutionException shutDown) {
            return false;
        }
    }

    private void drop() {
        closed = true;
        Socket current = socket;
        if (current == null) return;
        try {
            current.close();
        } catch (IOException ignored) {
            // Nothing left to do with it.
        }
    }

    private void run(String url) {
        try {
            InputStream in = connect(new URI(url));
            writer.scheduleWithFixedDelay(() -> frame(PING, new byte[0]), 10, 10, TimeUnit.SECONDS);
            read(new DataInputStream(in));
        } catch (Exception problem) {
            if (!closed) Log.w("shandalar", "relay: " + problem);
        } finally {
            inbox.add(new byte[] {CLOSED});
            drop();
            writer.shutdown();
        }
    }

    private InputStream connect(URI address) throws Exception {
        boolean tls = "wss".equals(address.getScheme());
        String host = address.getHost();
        int port = address.getPort() != -1 ? address.getPort() : tls ? 443 : 80;
        Socket link = new Socket();
        socket = link;
        link.connect(new InetSocketAddress(host, port), 15000);
        link.setTcpNoDelay(true);
        // Pings are answered every 10 s, so this much silence means it is dead.
        link.setSoTimeout(25000);
        if (tls) {
            SSLSocket secure = (SSLSocket) ((SSLSocketFactory) SSLSocketFactory.getDefault())
                    .createSocket(link, host, port, true);
            SSLParameters parameters = secure.getSSLParameters();
            parameters.setEndpointIdentificationAlgorithm("HTTPS"); // the certificate must name the host
            secure.setSSLParameters(parameters);
            secure.startHandshake();
            socket = link = secure;
        }
        if (closed) throw new IOException("closed while connecting");

        byte[] nonce = new byte[16];
        random.nextBytes(nonce);
        String key = Base64.encodeToString(nonce, Base64.NO_WRAP);
        String path = address.getRawPath() + (address.getRawQuery() == null ? "" : "?" + address.getRawQuery());
        OutputStream stream = link.getOutputStream();
        stream.write(("GET " + path + " HTTP/1.1\r\nHost: " + host + ":" + port
                + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: "
                + key + "\r\n\r\n").getBytes(StandardCharsets.US_ASCII));

        InputStream in = link.getInputStream();
        ByteArrayOutputStream head = new ByteArrayOutputStream();
        int ending = 0; // how far into "\r\n\r\n"
        while (ending < 4) {
            int next = in.read();
            if (next < 0 || head.size() > 8192) throw new IOException("no answer to the handshake");
            head.write(next);
            ending = next == "\r\n\r\n".charAt(ending) ? ending + 1 : next == '\r' ? 1 : 0;
        }
        String[] lines = head.toString("US-ASCII").split("\r\n");
        String expected = Base64.encodeToString(MessageDigest.getInstance("SHA-1").digest(
                (key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").getBytes(StandardCharsets.US_ASCII)), Base64.NO_WRAP);
        boolean accepted = false;
        for (String line : lines) {
            int colon = line.indexOf(':');
            if (colon > 0 && line.substring(0, colon).equalsIgnoreCase("Sec-WebSocket-Accept"))
                accepted = line.substring(colon + 1).trim().equals(expected);
        }
        if (!lines[0].startsWith("HTTP/1.1 101") || !accepted) throw new IOException("refused: " + lines[0]);
        out = stream;
        return in;
    }

    private void read(DataInputStream in) throws IOException {
        ByteArrayOutputStream message = new ByteArrayOutputStream();
        int kind = -1; // of the message being put together
        for (;;) { // past close(), for the answer to it
            int first = in.readUnsignedByte();
            int second = in.readUnsignedByte();
            boolean last = (first & 0x80) != 0;
            int opcode = first & 0x0f;
            long length = second & 0x7f;
            // A server does not mask, and no extension was agreed.
            if ((first & 0x70) != 0 || (second & 0x80) != 0) throw new IOException("bad frame");
            if (length == 126) length = in.readUnsignedShort();
            else if (length == 127) length = in.readLong();
            if (length < 0 || length + message.size() > LARGEST_MESSAGE) throw new IOException("message too long");
            byte[] payload = new byte[(int) length];
            in.readFully(payload);

            if (opcode >= CLOSE) {
                if (opcode == CLOSE) return;
                if (opcode == PING) later(() -> frame(PONG, payload));
                continue;
            }
            if (opcode == TEXT_FRAME || opcode == BINARY_FRAME) {
                if (kind != -1) throw new IOException("message inside a message");
                kind = opcode == TEXT_FRAME ? TEXT : BINARY;
                message.write(kind);
            } else if (opcode != CONTINUATION || kind == -1) {
                throw new IOException("bad opcode");
            }
            message.write(payload);
            if (last) {
                inbox.add(message.toByteArray());
                message.reset();
                kind = -1;
            }
        }
    }

    // Writer thread only.
    private void frame(int opcode, byte[] payload) {
        OutputStream stream = out;
        if (stream == null) return;
        int length = payload.length;
        int extra = length < 126 ? 0 : length < 65536 ? 2 : 8;
        byte[] frame = new byte[2 + extra + 4 + length];
        frame[0] = (byte) (0x80 | opcode);
        frame[1] = (byte) (0x80 | (extra == 0 ? length : extra == 2 ? 126 : 127));
        for (int i = 0; i < extra; i++) frame[2 + i] = (byte) ((long) length >>> 8 * (extra - 1 - i));
        byte[] mask = new byte[4];
        random.nextBytes(mask);
        System.arraycopy(mask, 0, frame, 2 + extra, 4);
        for (int i = 0; i < length; i++) frame[2 + extra + 4 + i] = (byte) (payload[i] ^ mask[i & 3]);
        try {
            stream.write(frame);
            stream.flush();
        } catch (IOException gone) {
            drop();
        }
    }
}
