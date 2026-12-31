/* Spike for online duels (docs/online-duels-scope.md): messages between the
 * two players, polled without blocking. Either one direct TCP connection, with
 * no encryption, which binds loopback unless told otherwise, or each player's
 * WebSocket to the relay (relay/), encrypted for wss://. Nothing checks who
 * the other player is, so it stays behind SHANDALAR_ONLINE_SPIKE. */
#ifndef SHANDALAR_ONLINE_LINK_H
#define SHANDALAR_ONLINE_LINK_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* "host:[address:]port" or "join:address:port" for a direct connection,
 * "host:<url>" or "join:<url>" with a ws:// or wss:// room address for the
 * relay; NULL when not asked for. ws:// only reaches this machine. */
const char *online_link_spec(void);
/* A spec chosen in the game, ahead of the environment's; "" or NULL ends it. */
void online_link_set_spec(const char *spec);
/* This device's own 32 hex digits: the relay gives the seat back to whoever
 * returns with them. Before online_link_start. */
void online_link_set_token(const char *token);
/* Starts listening or connecting. Returns 0 for a bad spec or socket error. */
int online_link_start(const char *spec);
int online_link_is_host(void);
/* Accepts or finishes connecting; 1 once the peer is there, -1 if lost. */
int online_link_poll(void);
/* 1 if queued and sent, 0 if the link is gone. */
int online_link_send(uint8_t type, const void *data, uint32_t size);
/* Through the relay, the other player has dropped out of the room. The link
 * stays open, and online_link_poll returns 1 again once they are back. */
#define ONLINE_PEER_LEFT (-2)
/* 1 with one message, 0 for none yet, ONLINE_PEER_LEFT, or -1 when closed or
 * the peer sent more than `capacity`. */
int online_link_receive(uint8_t *type, void *data, uint32_t capacity, uint32_t *size);
void online_link_close(void);

#ifdef __cplusplus
}
#endif

#endif
