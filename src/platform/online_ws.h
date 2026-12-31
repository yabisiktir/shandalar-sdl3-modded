/* The WebSocket under online_link.c when the duel goes through the relay
 * (relay/src/relay.js). One connection; each platform brings its own, with
 * TLS for wss:// addresses. */
#ifndef SHANDALAR_ONLINE_WS_H
#define SHANDALAR_ONLINE_WS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Starts connecting. 0 if it cannot even start. */
int online_ws_open(const char *url);
/* 1 if queued, 0 if the connection is gone. A binary message of the type byte
 * followed by the data. */
int online_ws_send(uint8_t type, const void *data, uint32_t size);
/* One arrived message: 1 with it, 0 for none yet, -1 once closed with nothing
 * left or if it is longer than `capacity`. A text message (the relay's own)
 * sets *is_text and fills `data`; a binary one sets *type from its first byte
 * and `data` from the rest. */
int online_ws_take(int *is_text, uint8_t *type, void *data, uint32_t capacity, uint32_t *size);
/* Lets what is queued go out, then closes. */
void online_ws_close(void);

#ifdef __cplusplus
}
#endif

#endif
