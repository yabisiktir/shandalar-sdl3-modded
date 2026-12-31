// Checks what two players see, on the relay run by wrangler on this machine or,
// with RELAY_URL=wss://..., on a deployed one.
//   npm test
import { after, before, test } from "node:test";
import assert from "node:assert/strict";
import { spawn } from "node:child_process";

const PORT = 8797;
const DEPLOYED = process.env.RELAY_URL;
const BASE = DEPLOYED ?? `ws://127.0.0.1:${PORT}`;
let server;

// Fresh every run: a deployed relay's rooms outlive the test.
const LETTERS = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
const run = Array.from(crypto.getRandomValues(new Uint8Array(7)), (byte) => LETTERS[byte % 32]).join("");
const room = (number) => run + number;

before(async () => {
  if (DEPLOYED) return;
  server = spawn("npx", ["--no-install", "wrangler", "dev", "--ip", "127.0.0.1", "--port", String(PORT)], {
    env: { ...process.env, WRANGLER_SEND_METRICS: "false" },
    stdio: "ignore",
    detached: true,
  });
  for (let attempt = 0; attempt < 200; attempt++) {
    try {
      await fetch(`http://127.0.0.1:${PORT}/`);
      return;
    } catch {
      await new Promise((resolve) => setTimeout(resolve, 150));
    }
  }
  throw new Error("wrangler dev did not start");
});

after(() => server && process.kill(-server.pid));

const newToken = () =>
  Array.from(crypto.getRandomValues(new Uint8Array(16)), (byte) => byte.toString(16).padStart(2, "0")).join("");

// A player: everything received, in order. Each has a device's token of its own
// unless one is given.
function join(code, role, token = newToken()) {
  const socket = new WebSocket(`${BASE}/room/${code}?role=${role}&token=${token}`);
  socket.binaryType = "arraybuffer";
  const inbox = [];
  const waiting = [];
  const deliver = (item) => (waiting.length ? waiting.shift()(item) : inbox.push(item));
  socket.onmessage = (event) =>
    deliver(typeof event.data === "string" ? event.data : [...new Uint8Array(event.data)]);
  socket.onclose = (event) => deliver(`closed ${event.code}`);
  return {
    socket,
    next: () => (inbox.length ? Promise.resolve(inbox.shift()) : new Promise((resolve) => waiting.push(resolve))),
    opened: new Promise((resolve, reject) => {
      socket.onopen = resolve;
      socket.onerror = () => reject(new Error("refused"));
    }),
    inbox,
  };
}

const settle = () => new Promise((resolve) => setTimeout(resolve, 200));

test("two players are introduced and hear each other", { timeout: 10000 }, async () => {
  const host = join(room(2), "host");
  await host.opened;
  const guest = join(room(2), "guest");
  await guest.opened;
  assert.equal(await host.next(), "peer");
  assert.equal(await guest.next(), "peer");

  guest.socket.send(new Uint8Array([1, 2, 3]));
  assert.deepEqual(await host.next(), [1, 2, 3]);
  host.socket.send(new Uint8Array(200 * 1024).fill(7));
  assert.equal((await guest.next()).length, 200 * 1024);

  guest.socket.close();
  assert.equal(await host.next(), "gone");
  host.socket.close();
});

test("a player cannot fake the relay's messages", { timeout: 10000 }, async () => {
  const host = join(room(3), "host");
  await host.opened;
  const guest = join(room(3), "guest");
  await guest.opened;
  await host.next();
  await guest.next();
  guest.socket.send("gone");
  guest.socket.send(new Uint8Array([9]));
  assert.deepEqual(await host.next(), [9]);
  host.socket.close();
  guest.socket.close();
});

test("a room holds one host and one guest", { timeout: 10000 }, async () => {
  const host = join(room(4), "host");
  await host.opened;
  await assert.rejects(join(room(4), "host").opened);
  const guest = join(room(4), "guest");
  await guest.opened;
  await assert.rejects(join(room(4), "guest").opened);
  host.socket.close();
  guest.socket.close();
});

test("a player who comes back takes the seat over", { timeout: 10000 }, async () => {
  const token = newToken();
  const host = join(room(8), "host");
  await host.opened;
  const first = join(room(8), "guest", token);
  await first.opened;
  await host.next();
  await first.next();

  // The first connection is still open, as a phone's dropped one looks.
  const second = join(room(8), "guest", token);
  await second.opened;
  assert.equal(await host.next(), "gone");
  assert.equal(await host.next(), "peer");
  assert.equal(await second.next(), "peer");

  // Whatever the old one still says goes nowhere.
  try {
    first.socket.send(new Uint8Array([3]));
  } catch {
    // Already closed at this end.
  }
  await settle();
  second.socket.send(new Uint8Array([4]));
  assert.deepEqual(await host.next(), [4]);
  host.socket.send(new Uint8Array([5]));
  assert.deepEqual(await second.next(), [5]);
  await settle();
  assert.deepEqual(host.inbox, []);
  host.socket.close();
  second.socket.close();
  first.socket.close();
});

test("a host who leaves and comes back is introduced again", { timeout: 10000 }, async () => {
  const token = newToken();
  const host = join(room(9), "host", token);
  await host.opened;
  const guest = join(room(9), "guest");
  await guest.opened;
  await host.next();
  await guest.next();
  host.socket.close();
  assert.equal(await guest.next(), "gone");
  const again = join(room(9), "host", token);
  await again.opened;
  assert.equal(await again.next(), "peer");
  assert.equal(await guest.next(), "peer");
  again.socket.close();
  guest.socket.close();
});

test("what is said just before leaving still arrives", { timeout: 20000 }, async () => {
  for (let round = 0; round < 5; round++) {
    const code = run.slice(0, 6) + "Z" + "ABCDE"[round];
    const host = join(code, "host");
    await host.opened;
    const guest = join(code, "guest");
    await guest.opened;
    await host.next();
    await guest.next();
    host.socket.send(new Uint8Array(40000).fill(1));
    host.socket.send(new Uint8Array([6]));
    host.socket.close();
    assert.equal((await guest.next()).length, 40000);
    assert.deepEqual(await guest.next(), [6]);
    assert.equal(await guest.next(), "gone");
    guest.socket.close();
  }
});

test("rooms do not hear each other", { timeout: 10000 }, async () => {
  const host = join(room(5), "host");
  const guest = join(room(6), "guest");
  await Promise.all([host.opened, guest.opened]);
  guest.socket.send(new Uint8Array([1]));
  await settle();
  assert.deepEqual(host.inbox, []);
  host.socket.close();
  guest.socket.close();
});

test("an oversized message ends the sender's connection", { timeout: 10000 }, async () => {
  const host = join(room(7), "host");
  await host.opened;
  const guest = join(room(7), "guest");
  await guest.opened;
  await host.next();
  await guest.next();
  guest.socket.send(new Uint8Array(600 * 1024));
  assert.equal(await host.next(), "gone");
  assert.equal(await guest.next(), "closed 1009");
  host.socket.close();
});

test("bad codes and roles are refused", { timeout: 10000 }, async () => {
  for (const [code, role] of [["short", "host"], ["ABCDEFG0", "host"], ["ABCDEFG8", "judge"]])
    await assert.rejects(join(code, role).opened);
});
