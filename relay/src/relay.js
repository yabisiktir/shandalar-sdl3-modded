// Passes messages between the two players of a duel. It runs no game rules and
// stores nothing.
//
//   GET /room/<code>?role=host|guest&token=<32 hex>   upgraded to a WebSocket
//
// The token is the device's own. Coming back with it takes the seat over from
// the connection it left behind, which may not be known to be dead yet.
//
// Binary messages go to the other player as they are. The relay itself sends
// two text messages: "peer" once both are there, "gone" when the other leaves
// (or comes back, followed by "peer" again).
// Players cannot send text to each other, so neither can fake these.
import { DurableObject } from "cloudflare:workers";

// Eight characters with no 0/O or 1/I to mistype.
const ROOM = /^\/room\/([A-HJ-NP-Z2-9]{8})$/;
const ROLES = new Set(["host", "guest"]);
const TOKEN = /^[0-9a-f]{32}$/;
// A duel's largest message is a few tens of KB.
const MAX_MESSAGE = 512 * 1024;
const OPEN = 1;

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const room = url.pathname.match(ROOM);
    if (!room || !ROLES.has(url.searchParams.get("role")) || !TOKEN.test(url.searchParams.get("token") ?? ""))
      return new Response("not found", { status: 404 });
    if (request.headers.get("Upgrade")?.toLowerCase() !== "websocket")
      return new Response("expected a websocket", { status: 426 });
    return env.ROOMS.get(env.ROOMS.idFromName(room[1])).fetch(request);
  },
};

export class Room extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    // Answered without waking the object.
    ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair("ping", "pong"));
  }

  seat(role) {
    return this.ctx.getWebSockets(role).find((socket) => socket.readyState === OPEN);
  }

  other(role) {
    return this.seat(role === "host" ? "guest" : "host");
  }

  async fetch(request) {
    const query = new URL(request.url).searchParams;
    const role = query.get("role");
    const token = query.get("token");
    const seated = this.seat(role);
    if (seated && !this.ctx.getTags(seated).includes(token))
      return new Response("seat taken", { status: 409 });
    const [client, server] = Object.values(new WebSocketPair());
    if (seated) {
      this.other(role)?.send("gone");
      seated.close(4000, "replaced");
    }
    // The tags survive hibernation and say whose socket this is.
    this.ctx.acceptWebSocket(server, [role, token]);
    const peer = this.other(role);
    if (peer) {
      peer.send("peer");
      server.send("peer");
    }
    return new Response(null, { status: 101, webSocket: client });
  }

  webSocketMessage(socket, message) {
    if (typeof message === "string") return;
    if (message.byteLength > MAX_MESSAGE) {
      socket.close(1009, "too big");
      this.left(socket);
      return;
    }
    // Nothing more from a socket that was replaced.
    if (socket.readyState === OPEN) this.other(this.role(socket))?.send(message);
  }

  webSocketClose(socket) {
    this.left(socket);
  }

  webSocketError(socket) {
    this.left(socket);
  }

  role(socket) {
    return this.ctx.getTags(socket).find((tag) => ROLES.has(tag));
  }

  left(socket) {
    const role = this.role(socket);
    // Someone may already have taken the seat again.
    if (!this.seat(role)) this.other(role)?.send("gone");
    try {
      socket.close(1000);
    } catch {
      // Already closed.
    }
  }
}
