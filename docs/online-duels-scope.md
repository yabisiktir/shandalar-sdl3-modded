# Online duels: scope

Status: phase 0 (spike) done 2026-12-31, and the guest can now play its own
turns. Option B holds so far; see Spike results.

## Goal

Duel a friend, or find an opponent, from iOS, Android, macOS, Windows or the
browser build. Pairing two phones in the same room should be quick. A player
must not be able to attack the other's device or read the other's cards.

## What the code has today

The 1997 game's ManaLink play is partly reconstructed: `network.c`, the
`MultiDuelPage` dialogs, and sync calls throughout the engine and card code.
It cannot run. `magic_shell_port.c` stubs every `FamInterface_*` transport
call. The Duel menu's "Duel Opponent" entry is still wired to that page
(not tried in the running app).

### Security review of the current code

By present-day standards it is not fit to connect to anything. Nothing is
exposed today, because there is no transport. Reviewed by reading the code.

| Problem | Where | Effect with a hostile peer |
| --- | --- | --- |
| Received card choices are copied until a `-1`, with no limit | `network.c:149` | Writes past the caller's array |
| A received library is copied until a `-1`, with no limit | `duel_card_state.c:991` | Writes past `global_library` |
| Peer's packet type indexes a 20-entry name table, then `sprintf` into 100 bytes | `network.c:419-422` | Out-of-bounds read, stack overflow |
| `packet_size` and `packet_handle` are never set | `network.c:458-459` | Receive path cannot work; would crash |
| Only packet types 3, 4 and 0x16 are sent; the card-list send passes an unfilled header | `network.c:274`, `:801` | Send path cannot work |
| Card IDs from the peer are used as table indexes | `duel.c` mulligan, ante | Out-of-bounds read |
| Each side holds both hands and both libraries | design | A modified client sees everything |
| No authentication, encryption or version check of its own | design | Left to ManaLink, which is gone |
| DCI rating is computed and stored on the player's device; the opponent's comes from a file the peer sends | `magic_shell_dialog_gauntlet_duel.c:474`, `..._multi_session.c:29` | Anyone can set any rating |

### The DCI rating formula is broken

`magic_shell_dialog_network_match.c:196` computes the expected score as
`1 / (1 + diff/400*10)`; Elo is `1 / (1 + 10^(diff/400))`. It also scales only
the result by K. Running the function on this Mac:

| You | Opponent | Result | New rating |
| --- | --- | --- | --- |
| 1600 | 1600 | win | 1631 |
| 1600 | 1600 | loss | 1599 |
| 1600 | 1560 | win or loss | stored as 65535 |

Being exactly 40 points ahead divides by (almost) zero. Without fused
multiply-add (`-ffp-contract=off`) the same match stores 0, so platforms
disagree. Whether the 1997 binary does the same is not checked.

## The main decision: where the duel runs

| | A. Both run the engine (lockstep) | B. One player hosts | C. A server runs the duel |
| --- | --- | --- | --- |
| Sent over the network | Each decision | Decisions up, visible state down | Same as B |
| Opponent's cards hidden | No | From the guest, not from the host | Yes |
| Randomness | Must match exactly | Host only | Server only |
| Desync risk | High | None | None |
| Server | Relay only | Relay only | One engine process per duel |
| Suits | Trusting friends | Friends | Ranked play with strangers |

**Recommendation: B, with the protocol written so the host can later be a
server (C).**

A is what 1997 did, and it is the weakest here. The modded card code calls
`internal_rand` 177 times and `network_random` once; `internal_rand` ends in
the C library's `rand()`, which differs between platforms. Every card would
have to stay in step across five builds.

B is not safe against a cheating host: they can read the guest's hand and
choose the random numbers. That is the trade-off to accept for friend games.
The guest is protected, and the host accepts very little: "option N of the
list you sent me", checked against that list.

C removes the trade-off but needs the engine and game data on a server, one
process per duel (its state is global).

### Unknowns in B, to test first

1. Can the guest draw the duel screen from a received snapshot without running
   the rules? Card drawing calls into card code for some of what it shows.
2. Can every decision be routed to a remote seat? `duel_host.h` already names
   nine kinds of decision for the tests, which is the obvious hook. Not every
   prompt is confirmed to pass through it, and installing a host currently
   switches the whole engine to headless behaviour.

## Connecting

- **Transport:** a WebSocket to a small relay, over TLS. It works from all
  five builds and through home routers. A card game does not need the lower
  delay of WebRTC, which would add STUN and TURN servers.
- **End-to-end encryption:** use an established library (libsodium, or a Noise
  protocol implementation) with keys exchanged at pairing, so the relay cannot
  read or alter a duel.
- **Same Wi-Fi, no internet:** find each other with Bonjour (iOS) and NSD
  (Android) and connect directly.
- **Handshake:** protocol version and card-data hash, so mismatched builds are
  refused with a clear message.
- **Phones:** backgrounding drops the socket. Reconnect and resume are part of
  the first version; a backgrounded host pauses the duel.

## Pairing two phones

| Method | iOS and Android | Notes |
| --- | --- | --- |
| QR code | Yes | **Do first.** Carries the room and key; a camera is the proof of being there |
| Short typed code | Yes | **Do first.** For remote friends; both confirm matching symbols |
| Nearby list on same Wi-Fi | Yes | Cheap once LAN play exists |
| Bluetooth "hold phones together" | Likely | The tap-like option. Signal strength varies by phone, so confirm with symbols |
| NFC | No | See below |
| Wi-Fi Aware | Unproven | In iOS 26, but iPhone-to-Android is poorly documented |

NFC is a dead end for now. Android removed phone-to-phone Android Beam;
iPhone card emulation is limited to approved uses in the EEA; and reading NFC
on iOS needs the paid developer program, which this project's free-Apple-ID
signing does not have. The same applies to universal links, so use a custom
URL scheme. Check URL schemes and permission prompts under LiveContainer.

## Finding opponents and rating

- Identity: a key pair made on the device. No passwords or email.
- Availability: a "Looking for a duel" switch that lasts while the app is
  open. Push notifications need the paid Apple program.
- Matching: same card data, then closest rating, widening over time.
- Rating: Glicko-2 on the server, shown in the game as the DCI rating. The
  server records a result only when both players sign the same one.
- With a player as host, friends can farm each other and a host can cheat.
  Treat ratings as casual until duels run on a server (C).

## A risk outside the code

This repository ships no game assets. A public matchmaking service for a
Magic: The Gathering port is far more visible to the rights holder, and a
server running duels (C) would also hold their game data. A takedown is a real
possibility. Invite-only friend play keeps the exposure lowest.

## Phases

| Phase | Delivers | Size |
| --- | --- | --- |
| 0. Spike | Two copies on one Mac: one decision answered remotely, one snapshot drawn | Small, decides whether B holds |
| 1. LAN duel | All decisions and hidden-card filtering; QR and typed code; unranked | Large |
| 2. Internet | Relay, encryption, reconnect | Medium |
| 3. Nearby | Bluetooth pairing | Small to medium |
| 4. Matchmaking | Lobby, identities, casual rating | Medium |
| 5. Ranked | Server-run duels | Large, decide later |

Remove the old `network.c` receive and send paths when phase 1 replaces them,
and fix or replace the rating formula before anything shows a rating.

## Decisions (2026-12-31)

| Topic | Decision |
| --- | --- |
| Opponents | Friends only first; casual strangers later |
| Platforms | iPhone, Android, Mac and Windows; browser later |
| Relay | Cloudflare free plan (100,000 requests a day; 20 incoming WebSocket messages count as one) |
| Pairing | QR code and typed code |
| iPhone installs | Sideload tools |
| Identity | A key made on the device, plus a name |
| Ante | Optional, both players agree |
| First step | The spike (phase 0) |

Friends only means phases 0 to 2 are the first release, without a lobby or
rating. Keep the player key and protocol version from the start so both can be
added.

## Getting through firewalls

Both devices connect outward to the relay on port 443, and it passes messages
between them. Neither accepts an incoming connection, so there is no port
forwarding or address typing. The app reconnects to the same room when the
network changes. On the same Wi-Fi it may connect directly, falling back to
the relay where the network blocks that.

## Testing before the relay exists

- On one Mac: the iOS Simulator and an Android emulator. The Simulator reaches
  the Mac at `localhost`, the emulator at `10.0.2.2`.
- With a tester abroad: both devices join a private network app such as
  Tailscale, and the guest connects to the host's address on it. The tester
  needs a build and their own copy of the game data. The spike is not ready
  for this: it has no on-screen way to type the address.

## The relay (deployed 2026-12-31)

`relay/` is a Cloudflare Worker with one Durable Object per room. Each player
opens `wss://<relay>/room/<code>?role=host|guest&token=<32 hex>` and keeps it open for the
whole duel; the relay passes binary messages across and runs no rules. It says
`peer` when both are there and `gone` when one leaves. The code is eight
characters without 0/O or 1/I; a room takes one host and one guest. The token
is made once on each device; coming back with it takes the seat over from the
connection left behind.

Deploy it under a name nobody can guess, since the address is all that keeps
others from opening rooms: `cd relay && RELAY_NAME=<name> npm run deploy`,
after `npx wrangler login --scopes account:read user:read
workers_scripts:write`. The name is not written in the source; keep it in
`relay/.relay-name`, which git ignores. A new `workers.dev` subdomain took
about four minutes to get its certificate.

- `cd relay && npm install`, then `npm test`, or `npm run dev` to run it on
  this machine. No Cloudflare account is needed for either.
- The game: `SHANDALAR_ONLINE=host:ws://127.0.0.1:8787/room/TEST2345` for the
  Simulator, `join:ws://10.0.2.2:8787/room/TEST2345` in the emulator's
  property. Plain `ws://` is accepted only for those local addresses.
- Connections: `NSURLSession` on Apple, `dev/shandalar/RelaySocket.java` on
  Android. Windows and Linux have none yet.

Checked: the relay's tests, and an iPhone Simulator host with an Android
guest through it (mulligan, land, a cast, turns both ways, the host noticing
that the guest left, and the guest being told when a stand-in host left).

Over the internet, on the deployed relay: the same tests (`RELAY_URL=wss://...
npm test`), 27-36 ms there and back from the Mac, and the two devices through
`wss://` (mulligan, land, a cast, the turn passing to the host).

Not yet:

- Both devices were on one Mac and one network. Not tried from a phone on a
  mobile network or from another country.
- No limit on how often someone can open rooms, and nothing checks who joins
  beyond knowing the code. The relay can read what passes until the two ends
  encrypt it themselves.

Free plan (read 2026-12-31): 100,000 requests a day, where opening a
connection is one and 20 messages received by the relay are one, and 13,000
GB-s of awake time a day.
[Pricing](https://developers.cloudflare.com/durable-objects/platform/pricing/).

## The online screens (2026-12-31)

In Magic Duel, online play is on the Duel Opponent screen: your deck, "Host a
duel", "Join a duel", and "Rejoin <code>" after a duel that was cut off. It
needs a build configured with `-DSHANDALAR_ONLINE_SPIKE=ON
-DSHANDALAR_ONLINE_RELAY=wss://...`; without an address the screen is as
Manalink left it.

- Each player plays their own deck. The joining app sends its card list with
  its greeting, so the host needs no copy of the deck. The host checks that
  every card exists (not that the deck is legal for a format).
- Host: an eight-character code (the same until the game closes), Copy, then
  "Host duel". While waiting, up to ten minutes, the code stays on screen with
  "Play the computer instead".
- Join: type the code on the screen's keypad, or paste a message containing it.
- The joining player is told "You won", "You lost" or "The duel is a draw".
- An online match is one duel, without ante. Protocol version 5.

Checked between an iPhone Simulator and an Android emulator, each as host and
as guest: a deck that only one device had, the winner after a concede, Copy and
Paste on Android, joining by typing the code, each app sent to the background
for 30-40 s mid-duel, and Rejoin after the app was replaced.

Not yet:

- Copy and Paste on a real iPhone (the Simulator refuses its paste prompt).
- A duel played to the end by damage, or a draw.
- A real phone on a mobile network, and longer times in the background.
- The host's computer stand-in plays a random deck, not the guest's.

## Reconnecting (2026-12-31)

A dropped connection no longer ends the duel.

- The host holds the duel and, when it needs the guest, shows that they lost
  the connection, with "Let the computer play on". A guest who returns gets the
  board and the open question again. After two minutes of silence from a
  connected guest the host is offered the same.
- The guest shows "Reconnecting" or "The host lost the connection", with
  "Leave", and retries by itself.
- A guest whose app closed finds "Rejoin <code>" on the Duel Opponent screen.
- The apps ping every 10 s, to notice a dead connection.
- Protocol version 4.

Checked on an iPhone Simulator host and Android guest with a local relay: the
guest app closed and rejoined; the relay stopped under both, with an answer
given while offline, then restarted; the host app closed; the computer taking
over.

Not covered:

- A host whose app is closed loses the duel: it lives only in that app's
  memory. The guest waits until it leaves.
- Not tried: a real network change (Wi-Fi to mobile) and the two-minute offer.
- A guest sitting at a prompt notices its own drop only after answering it.

## The relay address in the apps (2026-12-31)

The Online screen asks for the relay's address if it has none, keeps it on the
device, and has "Change relay". Saving an empty field goes back to the address
the app was built with.

`build-android.sh` and `build-ios.sh` turn online play on, and build in the
address in `SHANDALAR_ONLINE_RELAY` if it is set (a build folder keeps what it
was last given). The release workflow takes it from the repository secret of
the same name. A secret keeps it out of the source and the logs, not out of the
apps: anyone who has a published APK or IPA can read it from the file.

Both players need apps from the same code and the same game data.

## Spike results (2026-12-31)

Run: iPhone Simulator as host, Android emulator as guest, on one Mac.

Worked, checked on both screens:

- The guest runs no rules and draws the duel from the host's snapshots.
- The guest plays its turns: mulligan, land, casting and paying, targeting a
  permanent or a player, attacking, blocking (blocker, then attacker) and
  discarding.
- The host is asked to block the guest's attacks.
- The guest's phase bar marks the current phase, the attack window opens and
  closes on both screens, and the guest is shown what the host casts, with its
  target.
- Guest closed mid-duel: the host noticed. Host app closed: the guest was told.
  What happens next is under Reconnecting.
- A guest started before the host retried and connected.
- A snapshot is 172 KB raw and about 6 KB compressed. Delay over a real
  network was not measured.

Learned:

- The engine runs on the UI thread, so every network wait has to call the
  platform pump as well as handle messages. Without it both screens froze and
  Android reported the app as not responding.
- With no computer in the game, the engine still treated seat 2 as the
  computer in many places. Fixed: discards picked at random, blockers chosen
  by the computer on both sides, and damage split between several blockers
  (this last one not yet seen in play). All of these apply only while a guest
  is connected.

Known gaps:

- Card scripts hold about 740 checks for the computer player and 280 for the
  human. Only central ones changed, so single cards may still choose for the
  guest.
- Windows that belong to one card (naming a card, Fireball and the like) open
  on the host.
- The notice for a card's ability ("Your opponent uses ...") is built but has
  not been seen in play.
- The host checks that a guest's pick is in range, not that the card allows it.
  Fix before playing anyone untrusted.
- The host's phase stops decide when the guest gets priority.
- The host is told the computer's mulligan choice before the guest is asked.
- Face-down cards on the battlefield or in exile may reveal what they are.
- Android as host, iOS as guest, Mac and Windows.
- Encryption: the direct link is plain TCP, for loopback or a private network
  only. The relay connection is described above.

Not tried: answering the other player's spell, library search, yes/no, number
and color choices, graveyard picks, a duel played to the end.

To run it: configure with `-DSHANDALAR_ONLINE_SPIKE=ON`. Host: start the app
with `SHANDALAR_ONLINE=host:47000` (Simulator:
`SIMCTL_CHILD_SHANDALAR_ONLINE`). Guest on the emulator:
`adb shell setprop debug.shandalar.online join:10.0.2.2:47000`. Then start a
Solo Duel on both.

## Sources

- [iOS capabilities by account type](https://docs.expo.dev/build-reference/ios-capabilities/)
  and [NFC on a free Apple ID](https://borel.one/blog/nfc-tags-with-a-free-apple-id)
  (third-party summaries; confirm in Apple's portal)
- [European Commission on Wi-Fi Aware in iOS 26](https://digital-markets-act.ec.europa.eu/factsheet-how-dma-making-smartphones-better-interoperability-and-data-portability-case-studies-2026-05-11_en)
- [NFC: iPhone and Android compared](https://nfcore.app/en-GB/guides/iphone-nfc-vs-android-nfc)
