/* What the Online screen (shandalar/src/online_ui.cpp) and an online duel
 * (online_spike.c) tell each other. A room is where two players meet on the
 * relay (relay/); its code is all a friend needs. Built only with
 * SHANDALAR_ONLINE_SPIKE. */
#ifndef SHANDALAR_ONLINE_ROOM_H
#define SHANDALAR_ONLINE_ROOM_H

#ifdef __cplusplus
extern "C" {
#endif

#define ONLINE_ROOM_CODE 8

/* The 32 characters a code is made of. */
extern const char online_room_letters[];
/* The relay the two meet on, as "wss://host": the one saved on this device,
 * else the one this build came with, else "". */
const char *online_room_relay(void);
/* Saves an address typed or pasted, with or without "wss://". Empty goes back
 * to the build's own. 0 if there is then none to use. */
int online_room_set_relay(const char *text);
/* A new code, at random: ONLINE_ROOM_CODE characters and a zero. */
void online_room_new_code(char *code);
/* The next match is played with a friend in that room. */
void online_room_host(const char *code);
void online_room_join(const char *code);
/* Back to matches against the computer. */
void online_room_leave(void);
/* 0 for none, 1 hosting, 2 joining. */
int online_room_chosen(void);
/* What a duel is waiting for. */
enum
{
  ONLINE_NOT_WAITING,
  ONLINE_HOST_WAITS_TO_START, /* for a friend to join */
  ONLINE_GUEST_WAITS_TO_START, /* for the host */
  ONLINE_FRIEND_DROPPED, /* host: the guest's connection went */
  ONLINE_FRIEND_SLOW,    /* host: no answer for a long while */
  ONLINE_RECONNECTING,   /* guest: its own connection went */
  ONLINE_HOST_DROPPED    /* guest: the host's did */
};
int online_room_waiting(void);
const char *online_room_code(void);
/* The host plays the computer instead; the guest goes back to the menu. */
void online_room_stop_waiting(void);
/* Host, after ONLINE_FRIEND_SLOW: ask again later. */
void online_room_keep_waiting(void);
/* Called every frame: lets the host hear a returning guest while nothing else
 * reads the connection. */
void online_room_tick(void);
/* The room of a duel this device joined and never saw the end of, or "". */
const char *online_room_dropped_code(void);

#ifdef __cplusplus
}
#endif

#endif
