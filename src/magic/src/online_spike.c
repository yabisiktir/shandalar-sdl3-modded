#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>
#include <miniz.h>

#include "defs.h"
#include "magic/src/duel_engine.h"
#include "magic/src/game_support.h"
#include "magic/src/global_duel_ui_ids.h"
#include "magic/src/global_state.h"
#include "magic/src/online_room.h"
#include "magic/src/online_spike.h"
#include "magic/src/shared_startup.h"
#include "magic/src/turn_control.h"
#include "manalinkeh/zone_actions.h"
#include "platform/online_link.h"

extern int global_available_slots;
extern card_ext_t card_ext[2][151];
void dispatch_duel_engine_message(MSG *message);
extern int g_duel_main_window_closing;
extern int g_duel_selected_player_card;   /* whose phase is marked */
extern int g_duel_selected_opponent_card; /* the phase marked */
extern int g_duel_selection_pending;      /* creatures in the attack window */
int manalinkeh_determine_start_duel_winner(void); /* 1 seat 0, 0 seat 1, -1 neither */
int manalinkeh_CardTypeFromID(int csvid);
int update_duel_selection_display(int player, int phase);
void layout_attack_phase_window(HWND hwnd);

#define PROTOCOL 5
#define HIDDEN_CARD (-2)
#define WAIT_SECONDS 600 /* a friend has to be told the code and type it */
#define RETRY_MS 2000
#define SLOW_MS 120000 /* silence after which the host is offered a way out */
/* What the guest's duel reports: the menu goes back without a result screen
 * or anything on the player's record. */
#define DUEL_NOT_OURS 3

#define GUEST_SEAT 1 /* as the host numbers them */
#define LIST_LIMIT 500
#define DECK_ENTRIES 200 /* what a deck holds in g_initial_library */

enum { MSG_HELLO = 1, MSG_STATE, MSG_ASK, MSG_ANSWER, MSG_END, MSG_NOTICE };
/* The byte with MSG_END: why the guest's part is over. An older guest takes
 * one it does not know as "the host has ended the duel". */
enum { END_NO_REASON, END_COMPUTER, END_VERSIONS, END_YOU_WON, END_YOU_LOST, END_DRAW, END_DECK };
enum { ASK_MULLIGAN = 1, ASK_SELECT, ASK_DIALOG, ASK_NUMBER, ASK_COLOR, ASK_CARD, ASK_LIBRARY, ASK_DAMAGE };

/* A question for the guest. Seats in it are the host's. */
typedef struct
{
  uint32_t id;
  int32_t kind;
  int32_t value[6];
  int32_t has_extra;
  char text[1024];
  char title[200];
  target_selection_request_t request;
  int32_t cards[LIST_LIMIT];
  int32_t extra[LIST_LIMIT];
} Ask;

typedef struct
{
  uint32_t id;
  int32_t value;
  target_selection_result_t result;
} Answer;

/* A card the host's player cast or used. Seats in it are the host's. */
typedef struct
{
  int32_t player, card, target_player, target_card, activated;
} Notice;

/* Both ends must lay these out the same and number cards the same. */
typedef struct
{
  char magic[4];
  uint32_t protocol, instance_size, extension_size, card_count, card_hash;
} Hello;

/* What the guest brings: its build, and the cards of its deck, so that the
 * host needs no copy of the deck itself. */
typedef struct
{
  Hello hello;
  csvid_and_numcards deck[DECK_ENTRIES];
} Greeting;

/* Everything the duel screen is refreshed from, as one player may see it. */
typedef struct
{
  card_instance_t cards[2][151];
  card_ext_t extensions[2][151];
  int32_t graveyard[2][500], exile[2][500], library[2][500], ante[2][16];
  int32_t active_count[2], life[2], raw_mana[2][8], lich[2], stack_flags[32];
  target_t stack[32];
  PlayerCounters counters[2];
  int32_t phase, turn, mana_charge[8], stack_size;
  /* The phase bar and the attack window follow these. */
  int32_t marked_player, marked_phase, attackers;
} View;

static int s_role; /* 0 offline, 1 host, 2 guest */
static int s_guest_ready;
static View s_view, s_sent;
static uint8_t *s_packed;
static uint32_t s_packed_capacity;
static uint32_t s_ask_id;
static Ask s_ask;
/* The guest's own deck, or on the host the one the guest sent. */
static csvid_and_numcards s_deck[DECK_ENTRIES];
static char s_spec[320]; /* the link in use, to open again */
static char s_code[ONLINE_ROOM_CODE + 1];
static int s_chosen;  /* as online_room_chosen() says */
static int s_waiting; /* as online_room_waiting() says */
static int s_stop_waiting;

/* Host. */
static int s_guest_away; /* joined, but not connected now */
static int s_dismissed;  /* 1 the computer plays, 2 the games differ */
static int s_have_state; /* s_sent holds the board, for a guest who returns */
static int s_asking, s_answered;
static Answer s_answer;
static Uint64 s_again_at, s_asked_at;

/* ---- Rooms --------------------------------------------------------------- */

const char online_room_letters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

void online_room_new_code(char *code)
{
  uint8_t random[ONLINE_ROOM_CODE];
  int index;
  /* Whoever guesses a code can take the guest's seat. */
  arc4random_buf(random, sizeof(random));
  for (index = 0; index < ONLINE_ROOM_CODE; ++index)
    code[index] = online_room_letters[random[index] % 32];
  code[ONLINE_ROOM_CODE] = '\0';
}

static void choose_room(int role, const char *code)
{
  char spec[sizeof(s_spec)];
  s_chosen = role;
  snprintf(s_code, sizeof(s_code), "%s", code);
  snprintf(spec, sizeof(spec), "%s:%s/room/%s", role == 1 ? "host" : "join", online_room_relay(), s_code);
  online_link_set_spec(spec);
}

void online_room_host(const char *code) { choose_room(1, code); }
void online_room_join(const char *code) { choose_room(2, code); }

void online_room_leave(void)
{
  s_chosen = 0;
  s_waiting = 0;
  online_link_set_spec(NULL);
}

int online_room_chosen(void) { return s_chosen; }
int online_room_waiting(void) { return s_waiting; }
const char *online_room_code(void) { return s_code; }
void online_room_stop_waiting(void) { s_stop_waiting = 1; }
void online_room_keep_waiting(void) { s_asked_at = SDL_GetTicks(); }

static void set_waiting(int waiting)
{
  if (waiting && !s_waiting)
    s_stop_waiting = 0;
  s_waiting = waiting;
}

/* ---- What is kept on the device ------------------------------------------ */

static int online_file(const char *name, char *path, size_t size)
{
  char *folder = SDL_GetPrefPath("Shandalar", "Online");
  if (folder == NULL)
    return 0;
  snprintf(path, size, "%s%s", folder, name);
  SDL_free(folder);
  return 1;
}

/* Reads exactly `length` characters of those in `letters`. */
static int read_word(const char *name, const char *letters, char *word, size_t length)
{
  char path[1024];
  SDL_IOStream *file;
  int ok;
  word[0] = '\0';
  if (!online_file(name, path, sizeof(path)) || (file = SDL_IOFromFile(path, "rb")) == NULL)
    return 0;
  ok = SDL_ReadIO(file, word, length) == length;
  SDL_CloseIO(file);
  word[ok ? length : 0] = '\0';
  if (!ok || strspn(word, letters) != length)
    word[0] = '\0';
  return word[0] != '\0';
}

/* NULL removes it. */
static void write_word(const char *name, const char *word)
{
  char path[1024];
  SDL_IOStream *file;
  if (!online_file(name, path, sizeof(path)))
    return;
  if (word == NULL)
    SDL_RemovePath(path);
  else if ((file = SDL_IOFromFile(path, "wb")) != NULL)
  {
    SDL_WriteIO(file, word, strlen(word));
    SDL_CloseIO(file);
  }
}

/* "wss://host" from what was typed: the host alone will do. Plain "ws://" is
 * for a relay on this machine, which the link itself insists on. */
static int relay_address(const char *text, char *url, size_t size)
{
  static const char allowed[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-:";
  const char *scheme = "wss";
  size_t length, index;
  text += strspn(text, " \t\r\n");
  if (SDL_strncasecmp(text, "wss://", 6) == 0)
    text += 6;
  else if (SDL_strncasecmp(text, "https://", 8) == 0)
    text += 8;
  else if (SDL_strncasecmp(text, "ws://", 5) == 0)
  {
    scheme = "ws";
    text += 5;
  }
  length = strspn(text, allowed);
  if (length == 0 || length > 200 || text[length + strspn(text + length, "/ \t\r\n")] != '\0' ||
      (memchr(text, '.', length) == NULL && SDL_strncasecmp(text, "localhost", 9) != 0))
    return 0;
  snprintf(url, size, "%s://%.*s", scheme, (int)length, text);
  for (index = strlen(scheme) + 3; url[index] != '\0'; ++index)
    url[index] = (char)SDL_tolower((unsigned char)url[index]);
  return 1;
}

static char s_relay_url[256];
static int s_relay_read; /* the saved one has been looked for */

const char *online_room_relay(void)
{
  char path[1024], saved[256];
  SDL_IOStream *file;
  if (s_relay_read)
    return s_relay_url;
  s_relay_read = 1;
  if (!relay_address(SHANDALAR_ONLINE_RELAY, s_relay_url, sizeof(s_relay_url)))
    s_relay_url[0] = '\0';
  if (online_file("relay.url", path, sizeof(path)) && (file = SDL_IOFromFile(path, "rb")) != NULL)
  {
    size_t length = SDL_ReadIO(file, saved, sizeof(saved) - 1);
    SDL_CloseIO(file);
    saved[length] = '\0';
    relay_address(saved, s_relay_url, sizeof(s_relay_url)); /* leaves it if unusable */
  }
  return s_relay_url;
}

int online_room_set_relay(const char *text)
{
  char url[256];
  if (text[strspn(text, " \t\r\n")] == '\0')
    write_word("relay.url", NULL);
  else if (relay_address(text, url, sizeof(url)))
    write_word("relay.url", url);
  else
    return 0;
  s_relay_read = 0;
  return online_room_relay()[0] != '\0';
}

static void use_device_token(void)
{
  static const char digits[] = "0123456789abcdef";
  char token[33];
  uint8_t random[16];
  int index;
  if (!read_word("seat.key", digits, token, 32))
  {
    arc4random_buf(random, sizeof(random));
    for (index = 0; index < 16; ++index)
    {
      token[index * 2] = digits[random[index] >> 4];
      token[index * 2 + 1] = digits[random[index] & 15];
    }
    token[32] = '\0';
    write_word("seat.key", token);
  }
  online_link_set_token(token);
}

const char *online_room_dropped_code(void)
{
  static char code[ONLINE_ROOM_CODE + 1];
  read_word("joined.room", online_room_letters, code, ONLINE_ROOM_CODE);
  return code;
}

static void note(const char *format, ...)
{
  va_list arguments;
  char line[256];
  va_start(arguments, format);
  vsnprintf(line, sizeof(line), format, arguments);
  va_end(arguments);
  SDL_Log("online spike: %s", line);
}

static Hello describe_this_build(void)
{
  Hello hello = {{'S', 'H', 'O', 'D'}, PROTOCOL, sizeof(card_instance_t), sizeof(card_ext_t), 0, 2166136261u};
  int index;
  hello.card_count = (uint32_t)global_available_slots;
  for (index = 0; index < global_available_slots; ++index)
    hello.card_hash = (hello.card_hash ^ (uint32_t)CardIDFromInternalIndex((unsigned int)index)) * 16777619u;
  return hello;
}

/* Keeps the window alive while the duel thread, which is the UI thread, waits.
 * 0 once the player has closed the duel. */
static int pump(void)
{
  MSG message;
  /* PeekMessage alone neither reads SDL events nor draws a frame. */
  shandalar_win32_pump(FALSE);
  while (PeekMessageA(&message, (HWND)0, 0, 0, PM_REMOVE))
  {
    if (message.message == WM_QUIT)
    {
      PostQuitMessage((int)message.wParam);
      return 0;
    }
    dispatch_duel_engine_message(&message);
  }
  SDL_Delay(10);
  return g_duel_main_window_closing == 0;
}

static int allocate_packed(void)
{
  if (s_packed == NULL)
  {
    s_packed_capacity = (uint32_t)mz_compressBound(sizeof(View)) + sizeof(uint32_t);
    s_packed = malloc(s_packed_capacity);
  }
  return s_packed != NULL;
}

static void forget_guest(void)
{
  s_guest_ready = s_guest_away = s_dismissed = s_have_state = s_asking = s_answered = 0;
  s_again_at = 0;
  duel_turn_control.remote = 0;
}

void online_spike_begin(void)
{
  const char *spec = online_link_spec();
  forget_guest();
  s_role = 0;
  s_waiting = 0;
  memset(&s_sent, 0, sizeof(s_sent));
  if (spec == NULL)
    return;
  snprintf(s_spec, sizeof(s_spec), "%s", spec);
  /* The deck chosen for this device's own seat, before any card is drawn. */
  memcpy(s_deck, g_initial_library[0], sizeof(s_deck));
  use_device_token();
  if (!online_link_start(spec) || !allocate_packed())
  {
    note("cannot open %s", spec);
    return;
  }
  s_role = online_link_is_host() ? 1 : 2;
  note("%s %s", s_role == 1 ? "hosting" : "joining", spec);
}

int online_spike_is_guest(void) { return s_role == 2; }

static void send_view(void);
static void send_to_guest(uint8_t type, const void *data, uint32_t size);

void online_spike_end(void)
{
  if (s_role == 1 && s_guest_ready && !s_guest_away)
  {
    /* Read from the board, not from how the duel was left: conceding leaves
     * by another way than the last blow does. */
    int winner = manalinkeh_determine_start_duel_winner();
    uint8_t reason = winner == 1                        ? END_YOU_LOST
                     : winner == 0                      ? END_YOU_WON
                     : g_life[0] <= 0 && g_life[1] <= 0 ? END_DRAW
                                                        : END_NO_REASON;
    send_view(); /* the board as it ended */
    send_to_guest(MSG_END, &reason, 1);
    note("duel ended, reason %u", (unsigned)reason);
  }
  if (s_role != 0)
    online_link_close();
  s_role = 0;
  s_waiting = 0;
  forget_guest();
}

/* ---- Host ---------------------------------------------------------------- */

static void guest_is_away(const char *why)
{
  if (s_guest_ready && !s_guest_away)
  {
    note("guest away (%s)", why);
    s_guest_away = 1;
  }
}

/* To a guest who is there; one who is not gets the board when it returns. */
static void send_to_guest(uint8_t type, const void *data, uint32_t size)
{
  if (s_guest_ready && !s_guest_away && !online_link_send(type, data, size))
    guest_is_away("send failed");
}

static int other(int player) { return player == 0 ? 1 : player == 1 ? 0 : player; }

static int on_the_stack(int player, int card)
{
  int index;
  for (index = 0; index < 32 && global_stack_cards[index].player != -1; ++index)
    if (global_stack_cards[index].player == player && global_stack_cards[index].card == card)
      return 1;
  return 0;
}

static void turn_card_around(card_instance_t *card)
{
  int target;
  if (card->internal_card_id == -1)
    return;
  card->state ^= STATE_OWNED_BY_OPPONENT;
  card->damage_source_player = (int8_t)other(card->damage_source_player);
  card->damage_target_player = (int8_t)other(card->damage_target_player);
  card->parent_controller = other(card->parent_controller);
  for (target = 0; target < 19; ++target)
    card->targets[target].player = other(card->targets[target].player);
}

/* The guest sits in seat 1 here and in seat 0 on their own screen. The host's
 * hand and both libraries stay behind. */
static void build_guest_view(View *view)
{
  int seat, index;
  memset(view, 0, sizeof(*view));
  for (seat = 0; seat < 2; ++seat)
  {
    int from = 1 - seat;
    for (index = 0; index < 151; ++index)
    {
      card_instance_t *card = &view->cards[seat][index];
      *card = global_card_instances[from][index];
      card->ext = NULL; /* an address in this process */
      if (from == 0 && card->internal_card_id != -1 && (card->state & STATE_IN_PLAY) == 0 &&
          !on_the_stack(from, index))
      {
        memset(card, 0, sizeof(*card));
        card->internal_card_id = HIDDEN_CARD;
        continue; /* and its extension stays zero */
      }
      turn_card_around(card);
      view->extensions[seat][index] = card_ext[from][index];
    }
    for (index = 0; index < 500; ++index)
    {
      view->graveyard[seat][index] = global_graveyard_slots[from][index];
      view->exile[seat][index] = global_exile[from][index];
      view->library[seat][index] = global_library[from][index] == -1 ? -1 : 0;
    }
    memcpy(view->ante[seat], global_ante_cards[from], sizeof(view->ante[seat]));
    memcpy(view->raw_mana[seat], g_raw_mana_available[from], sizeof(view->raw_mana[seat]));
    view->active_count[seat] = g_active_cards_count[from];
    view->life[seat] = g_life[from];
    view->lich[seat] = g_lich_active[from];
    view->counters[seat] = player_counters[from];
  }
  for (index = 0; index < 32; ++index)
  {
    view->stack[index] = global_stack_cards[index];
    view->stack[index].player = other(view->stack[index].player);
    view->stack_flags[index] = g_stack_prompt_flags[index];
  }
  view->phase = (int32_t)g_current_phase;
  view->turn = other(g_current_turn);
  memcpy(view->mana_charge, g_mana_charge, sizeof(view->mana_charge));
  view->stack_size = g_stack_size;
  view->marked_player = other(g_duel_selected_player_card);
  view->marked_phase = g_duel_selected_opponent_card;
  view->attackers = g_duel_selection_pending;
}

static void send_state(void)
{
  mz_ulong length = s_packed_capacity - sizeof(uint32_t);
  uint32_t raw = sizeof(View);
  if (mz_compress2(s_packed + sizeof(uint32_t), &length, (const unsigned char *)&s_sent, sizeof(View), 1) != MZ_OK)
    return;
  memcpy(s_packed, &raw, sizeof(raw));
  send_to_guest(MSG_STATE, s_packed, (uint32_t)length + sizeof(uint32_t));
  note("sent state, %u bytes (%u unpacked)", (unsigned)length, (unsigned)raw);
}

static void send_view(void)
{
  build_guest_view(&s_view);
  if (s_have_state && memcmp(&s_view, &s_sent, sizeof(View)) == 0)
    return;
  s_sent = s_view;
  s_have_state = 1;
  send_state();
}

void online_spike_publish(void)
{
  /* Never a position the AI is only trying out. */
  if (s_role == 1 && s_guest_ready && g_duel_ai_mode_state != 1)
    send_view();
}

void online_spike_announce(int player, int card, int activated)
{
  Notice notice = {player, card, -1, -1, activated};
  const card_instance_t *instance;
  if (s_role != 1 || !s_guest_ready || g_duel_ai_mode_state == 1 || (unsigned)player > 1 || (unsigned)card > 150 ||
      online_spike_remote_seat(player))
    return;
  instance = &global_card_instances[player][card];
  if (instance->number_of_targets == 1)
  {
    notice.target_player = instance->targets[0].player;
    notice.target_card = instance->targets[0].card;
  }
  /* The card has to be in the guest's picture before it can be shown. */
  send_view();
  send_to_guest(MSG_NOTICE, &notice, sizeof(notice));
}

/* While nothing has been said yet, a lost link is simply opened again: a phone
 * that was in the background finds its own gone. 0 while there is none. */
static int link_is_back(Uint64 *again_at)
{
  if (*again_at == 0)
    return 1;
  if (SDL_GetTicks() < *again_at)
    return 0;
  if (!online_link_start(s_spec))
  {
    *again_at = SDL_GetTicks() + RETRY_MS;
    return 0;
  }
  *again_at = 0;
  return 1;
}

/* A guest has arrived, for the first time or again. */
/* The guest is not trusted with more than a list of real cards. */
static int deck_is_sound(const csvid_and_numcards *deck)
{
  int index, total = 0;
  for (index = 0; index < DECK_ENTRIES; ++index)
  {
    int id = deck[index].csvid, count = deck[index].numcards, type;
    if (count == 0 || id == -1)
      continue;
    if (count < 0 || count > LIST_LIMIT || id < 0 || id >= global_available_slots)
      return 0;
    type = manalinkeh_CardTypeFromID(id);
    if (type < 0 || global_cards_data[type].id != id)
      return 0;
    total += count;
  }
  return total > 0 && total <= LIST_LIMIT;
}

static void greet(const Greeting *theirs, uint32_t size)
{
  Hello mine = describe_this_build();
  if (!s_dismissed && (size != sizeof(*theirs) || memcmp(&mine, &theirs->hello, sizeof(mine)) != 0))
  {
    note("guest has a different build or game data; refused");
    s_dismissed = 2;
  }
  /* A guest who returns keeps the deck it began with. */
  if (!s_dismissed && !s_guest_ready)
  {
    if (deck_is_sound(theirs->deck))
      memcpy(s_deck, theirs->deck, sizeof(s_deck));
    else
    {
      note("guest's deck cannot be used; refused");
      s_dismissed = 3;
    }
  }
  if (s_dismissed)
  {
    uint8_t reason = s_dismissed == 2 ? END_VERSIONS : s_dismissed == 3 ? END_DECK : END_COMPUTER;
    online_link_send(MSG_END, &reason, 1);
    return;
  }
  if (s_guest_ready)
    note("guest is back");
  else
    note("guest joined, %u cards", (unsigned)mine.card_count);
  s_guest_ready = 1;
  s_guest_away = 0;
  /* From now on the engine asks for this seat as it does for the host's. */
  duel_turn_control.remote = 1u << GUEST_SEAT;
  if (s_have_state)
    send_state();
  if (s_asking)
  {
    s_asked_at = SDL_GetTicks();
    send_to_guest(MSG_ASK, &s_ask, sizeof(s_ask));
  }
}

/* Takes in whatever the host's link has: a guest arriving, or an answer. */
static void host_listen(void)
{
  union
  {
    Greeting hello;
    Answer answer;
  } in;
  uint8_t type;
  uint32_t size;
  int state;

  if (s_role != 1 || !link_is_back(&s_again_at))
    return;
  state = online_link_poll();
  if (state > 0)
    state = online_link_receive(&type, &in, sizeof(in), &size);
  if (state == ONLINE_PEER_LEFT)
    guest_is_away("left the room");
  else if (state < 0)
  {
    guest_is_away("connection lost");
    s_again_at = SDL_GetTicks() + RETRY_MS;
  }
  else if (state > 0 && type == MSG_HELLO)
    greet(&in.hello, size);
  else if (state > 0 && type == MSG_ANSWER && size == sizeof(Answer) && s_asking && in.answer.id == s_ask.id)
  {
    s_answer = in.answer;
    s_answered = 1;
  }
}

void online_room_tick(void) { host_listen(); }

/* The computer takes the seat over from here. The link stays open so that a
 * guest who turns up later can be told. */
static void dismiss_guest(void)
{
  uint8_t reason = END_COMPUTER;
  note("the computer plays on");
  send_to_guest(MSG_END, &reason, 1);
  s_dismissed = 1;
  s_guest_ready = s_guest_away = 0;
  duel_turn_control.remote = 0;
}

static int wait_for_guest(void)
{
  Uint64 give_up = SDL_GetTicks() + WAIT_SECONDS * 1000;

  if (s_guest_ready)
    return 1;
  if (s_dismissed)
    return 0;
  note("waiting for a guest");
  set_waiting(ONLINE_HOST_WAITS_TO_START);
  while (!s_stop_waiting && !s_dismissed && SDL_GetTicks() < give_up && pump())
  {
    host_listen();
    if (s_guest_ready)
    {
      set_waiting(ONLINE_NOT_WAITING);
      return 1;
    }
  }
  note("no guest came");
  set_waiting(ONLINE_NOT_WAITING);
  if (!s_dismissed)
    s_dismissed = 1;
  return 0;
}

void online_spike_wait_for_guest(void)
{
  /* Seat 1 plays the cards the guest sent. With no guest the computer keeps
     the deck the match was started with. */
  if (s_role == 1 && wait_for_guest())
    memcpy(g_initial_library[GUEST_SEAT], s_deck, sizeof(s_deck));
}

int online_spike_remote_seat(int seat)
{
  return s_role == 1 && s_guest_ready && (unsigned)seat < 2 && g_duel_ai_mode_state != 1 &&
         (duel_turn_control.remote & (1u << seat_controller(seat))) != 0;
}

static Ask *new_ask(int kind, const char *text)
{
  memset(&s_ask, 0, sizeof(s_ask));
  s_ask.kind = kind;
  snprintf(s_ask.text, sizeof(s_ask.text), "%s", text != NULL ? text : "");
  return &s_ask;
}

/* Sends the question and keeps the window alive until the answer comes, through
 * any dropped connection. */
static int ask_guest(Ask *ask, Answer *answer)
{
  if (!s_guest_ready || g_duel_main_window_closing != 0)
    return 0;
  send_view();
  ask->id = ++s_ask_id;
  s_asking = 1;
  s_answered = 0;
  s_asked_at = SDL_GetTicks();
  send_to_guest(MSG_ASK, ask, sizeof(*ask));
  note("asked %u, kind %d: %.60s", (unsigned)ask->id, (int)ask->kind,
       ask->kind == ASK_SELECT ? ask->request.prompt : ask->text);
  set_duel_prompt_context(g_duel_prompt_context_hwnd, "Waiting for the other player.", 0);
  while (s_guest_ready && !s_answered && pump())
  {
    host_listen();
    set_waiting(s_guest_away                             ? ONLINE_FRIEND_DROPPED
                : SDL_GetTicks() - s_asked_at > SLOW_MS ? ONLINE_FRIEND_SLOW
                                                        : ONLINE_NOT_WAITING);
    if (s_waiting && s_stop_waiting)
      dismiss_guest();
  }
  s_asking = 0;
  set_waiting(ONLINE_NOT_WAITING);
  set_duel_prompt_context(g_duel_prompt_context_hwnd, NULL, 0);
  if (s_answered)
  {
    *answer = s_answer;
    return 1;
  }
  /* The host is closing the duel: stop asking this seat, and let
   * online_spike_end() tell the guest how it came out. */
  if (s_guest_ready)
    duel_turn_control.remote = 0;
  return 0;
}

int online_spike_ask_mulligan(void)
{
  Answer answer;
  if (s_role != 1 || !wait_for_guest() || !ask_guest(new_ask(ASK_MULLIGAN, NULL), &answer) ||
      (unsigned)answer.value > 1)
    return -1;
  note("guest chose to %s", answer.value ? "mulligan" : "keep");
  return answer.value;
}

/* A pick the engine can safely index with. Whether it fits what was asked is
 * not checked here. */
static int selection_is_sound(const target_selection_result_t *result)
{
  int player = result->target_player, card = result->target_card;
  if (result->selection_code == -2)
    return player == -1 && (card == -1 || card == -2);
  if (result->selection_code != 0 || (unsigned)player > 1)
    return 0;
  if (card >= DUEL_EXILE_ACTION_BASE)
    return card < DUEL_EXILE_ACTION_BASE + 2 * LIST_LIMIT;
  if (card >= DUEL_GRAVEYARD_ACTION_BASE)
    return card < DUEL_GRAVEYARD_ACTION_BASE + LIST_LIMIT;
  return card == -1 || (card >= 0 && card <= 150 && global_card_instances[player][card].internal_card_id != -1);
}

int online_spike_ask_select(const target_selection_request_t *request, target_selection_result_t *result)
{
  Answer answer;
  Ask *ask = new_ask(ASK_SELECT, NULL);
  ask->request = *request;
  ask->value[0] = g_duel_zone_actions_enabled;
  result->selection_code = -2;
  result->target_player = -1;
  result->target_card = -1;
  if (ask_guest(ask, &answer))
  {
    if (selection_is_sound(&answer.result))
    {
      *result = answer.result;
      note("guest picked code %d player %d card %d", result->selection_code, result->target_player,
           result->target_card);
    }
    else
      note("refused a pick that does not exist");
  }
  return result->selection_code == 0;
}

/* The answer's number if it lies within, else the fallback. */
static int ask_number_between(Ask *ask, int low, int high, int fallback)
{
  Answer answer;
  if (!ask_guest(ask, &answer) || answer.value < low || answer.value > high)
    return fallback;
  note("guest answered %d", (int)answer.value);
  return answer.value;
}

int online_spike_ask_dialog(int bigcard_player, int bigcard_card, int smallcard_player, int smallcard_card,
                            const char *prompt, int fallback)
{
  Ask *ask = new_ask(ASK_DIALOG, prompt);
  ask->value[0] = bigcard_player;
  ask->value[1] = bigcard_card;
  ask->value[2] = smallcard_player;
  ask->value[3] = smallcard_card;
  return ask_number_between(ask, -1, 31, fallback);
}

int online_spike_ask_number(const char *prompt, int maximum)
{
  Ask *ask = new_ask(ASK_NUMBER, prompt);
  ask->value[0] = maximum;
  return ask_number_between(ask, 0, maximum, 0);
}

int online_spike_ask_color(const char *prompt, int color_names, int fallback, unsigned int available)
{
  Ask *ask = new_ask(ASK_COLOR, prompt);
  ask->value[0] = color_names;
  ask->value[1] = fallback;
  ask->value[2] = (int32_t)available;
  return ask_number_between(ask, 0, 7, fallback);
}

/* A choice from a list of cards: its index, or -1. */
static int ask_from_list(int kind, const int *cards, const int *extra, int count, const char *prompt,
                         const char *title, int flag, int extra_is_allowed)
{
  Ask *ask;
  int index, chosen;
  if (cards == NULL || count < 0 || count > LIST_LIMIT)
    return -1;
  ask = new_ask(kind, prompt);
  snprintf(ask->title, sizeof(ask->title), "%s", title != NULL ? title : "");
  ask->value[0] = count;
  ask->value[1] = flag;
  ask->has_extra = extra != NULL;
  for (index = 0; index < count; ++index)
  {
    ask->cards[index] = cards[index];
    ask->extra[index] = extra != NULL ? extra[index] : 0;
  }
  chosen = ask_number_between(ask, -1, count - 1, -1);
  if (chosen >= 0 && (cards[chosen] == -1 || (extra_is_allowed && extra != NULL && !extra[chosen])))
    chosen = -1;
  return chosen;
}

int online_spike_ask_card(const int *cards, const int *allowed, int count, const char *prompt, int allow_cancel,
                          const char *title)
{
  return ask_from_list(ASK_CARD, cards, allowed, count, prompt, title, allow_cancel, 1);
}

int online_spike_ask_library(const int *cards, int count, const char *title, int require_selection,
                             const char *prompt)
{
  return ask_from_list(ASK_LIBRARY, cards, NULL, count, prompt, title, require_selection, 0);
}

int online_spike_ask_damage_card(const int *cards, const int *damage, int count, const char *title,
                                 int allow_cancel, const char *prompt)
{
  return ask_from_list(ASK_DAMAGE, cards, damage, count, prompt, title, allow_cancel, 0);
}

/* ---- Guest --------------------------------------------------------------- */

/* The host is not trusted with more than pictures: every index it names has to
 * fit what this game loaded. */
static int card_id_fits(int id) { return id >= -1 && id < global_available_slots + 0x1000; }

static int view_is_sound(const View *view)
{
  int seat, index;
  if (view->stack_size < 0 || view->stack_size > 32 || view->attackers < 0 || view->attackers > 300 ||
      view->marked_player < -1 || view->marked_player > 1) /* -1: nothing marked yet */
    return 0;
  for (seat = 0; seat < 2; ++seat)
  {
    if (view->active_count[seat] < 0 || view->active_count[seat] > 150)
      return 0;
    for (index = 0; index < 151; ++index)
    {
      int id = view->cards[seat][index].internal_card_id;
      if (id != HIDDEN_CARD && !card_id_fits(id))
        return 0;
    }
    for (index = 0; index < 500; ++index)
      if (!card_id_fits(view->graveyard[seat][index]) || !card_id_fits(view->exile[seat][index]) ||
          !card_id_fits(view->library[seat][index]))
        return 0;
  }
  return 1;
}

static void apply_view(const View *view)
{
  int seat, index;
  EnterCriticalSection(&g_duel_render_lock);
  for (seat = 0; seat < 2; ++seat)
  {
    for (index = 0; index < 151; ++index)
    {
      card_instance_t *card = &global_card_instances[seat][index];
      *card = view->cards[seat][index];
      card_ext[seat][index] = view->extensions[seat][index];
      card->ext = &card_ext[seat][index];
      /* A face-down card: the opponent's hand is drawn as backs. */
      if (card->internal_card_id == HIDDEN_CARD)
        card->internal_card_id = 0;
    }
    memcpy(global_graveyard_slots[seat], view->graveyard[seat], sizeof(view->graveyard[seat]));
    memcpy(global_exile[seat], view->exile[seat], sizeof(view->exile[seat]));
    memcpy(global_library[seat], view->library[seat], sizeof(view->library[seat]));
    memcpy(global_ante_cards[seat], view->ante[seat], sizeof(view->ante[seat]));
    memcpy(g_raw_mana_available[seat], view->raw_mana[seat], sizeof(view->raw_mana[seat]));
    g_active_cards_count[seat] = view->active_count[seat];
    g_life[seat] = view->life[seat];
    g_lich_active[seat] = view->lich[seat];
    player_counters[seat] = view->counters[seat];
  }
  for (index = 0; index < 32; ++index)
  {
    global_stack_cards[index] = view->stack[index];
    g_stack_prompt_flags[index] = view->stack_flags[index];
  }
  g_current_phase = (phase_t)view->phase;
  g_current_turn = view->turn;
  memcpy(g_mana_charge, view->mana_charge, sizeof(view->mana_charge));
  g_stack_size = view->stack_size;
  g_attacking_creature_count = view->attackers;
  LeaveCriticalSection(&g_duel_render_lock);
  /* What the engine does at a change of phase: marks it on the phase bar and
     lets the attack window open or close. */
  update_duel_selection_display(view->marked_player, view->marked_phase);
  /* The message the engine posts after a change: repaint from these. */
  SendMessageA((HWND)g_duel_window_hwnd, 0x464, 0x30, 0);
  layout_attack_phase_window(g_duel_attack_phase_window_hwnd);
}

/* Shows what the other player just cast or used, as the game does for the
 * computer's. It closes by itself. */
static void show_notice(const Notice *notice)
{
  char text[300];
  int player, target_player, target_card = notice->target_card;
  if ((unsigned)notice->player > 1 || (unsigned)notice->card > 150 || notice->target_player < -1 ||
      notice->target_player > 1 || target_card < -1 || target_card > 150)
    return;
  player = other(notice->player);
  target_player = other(notice->target_player);
  snprintf(text, sizeof(text), "Your opponent %s %s%s.", notice->activated ? "uses" : "casts",
           get_displayed_card_name(player, notice->card),
           target_player == 0 && target_card == -1 ? " on you" : "");
  note("notice: %s", text);
  raw_do_dialog(player, notice->card, target_player, target_card, text, 0);
}

static int ask_is_sound(const Ask *ask)
{
  int index;
  switch (ask->kind)
  {
  case ASK_MULLIGAN:
  case ASK_SELECT:
  case ASK_NUMBER:
  case ASK_COLOR:
    return 1;
  case ASK_DIALOG:
    for (index = 0; index < 4; index += 2)
      if (ask->value[index] < -1 || ask->value[index] > 1 || ask->value[index + 1] < -1 ||
          ask->value[index + 1] > 0xff)
        return 0;
    return 1;
  case ASK_CARD:
  case ASK_LIBRARY:
  case ASK_DAMAGE:
    if (ask->value[0] < 0 || ask->value[0] > LIST_LIMIT)
      return 0;
    for (index = 0; index < ask->value[0]; ++index)
      if (!card_id_fits(ask->cards[index]))
        return 0;
    return 1;
  }
  return 0;
}

/* The pick came from this screen, where the guest is seat 0. */
static void turn_pick_around(target_selection_result_t *result)
{
  if (result->selection_code != 0)
    return;
  if (result->target_card >= DUEL_EXILE_ACTION_BASE)
  {
    int offset = result->target_card - DUEL_EXILE_ACTION_BASE;
    result->target_card =
        DUEL_EXILE_ACTION_BASE + other(offset / LIST_LIMIT) * LIST_LIMIT + offset % LIST_LIMIT;
  }
  result->target_player = other(result->target_player);
}

/* The last answer given, in case it was lost on the way. */
static Answer s_given;

/* Puts the host's question to the player with this game's own prompts. 0 once
 * the duel is closing. */
static int answer_ask(Ask *ask)
{
  Answer answer;
  int count = ask->value[0];
  HWND window = (HWND)g_duel_window_hwnd;

  ask->text[sizeof(ask->text) - 1] = '\0';
  ask->title[sizeof(ask->title) - 1] = '\0';
  /* Asked again after a dropped connection: the same answer. */
  if (ask->id == s_given.id)
  {
    online_link_send(MSG_ANSWER, &s_given, sizeof(s_given));
    return 1;
  }
  memset(&answer, 0, sizeof(answer));
  answer.id = ask->id;
  note("question %u, kind %d", (unsigned)ask->id, (int)ask->kind);
  switch (ask->kind)
  {
  case ASK_MULLIGAN:
    answer.value = MessageBoxA(window, "Take a mulligan?", "Your opening hand", MB_YESNO) == IDYES;
    break;
  case ASK_SELECT:
  {
    target_selection_request_t request = ask->request;
    request.prompt[sizeof(request.prompt) - 1] = '\0';
    request.player = other(request.player);
    request.owner = other(request.owner);
    request.allow_ai_player = ask->request.allow_human_player;
    request.allow_human_player = ask->request.allow_ai_player;
    answer.result.selection_code = -2;
    answer.result.target_player = -1;
    answer.result.target_card = -1;
    g_duel_zone_actions_enabled = ask->value[0];
    SendMessageA(window, 0x403, (WPARAM)&request, (LPARAM)&answer.result);
    g_duel_zone_actions_enabled = 0;
    turn_pick_around(&answer.result);
    break;
  }
  case ASK_DIALOG:
    answer.value = raw_do_dialog(other(ask->value[0]), ask->value[1], other(ask->value[2]), ask->value[3],
                                 ask->text, 1);
    break;
  case ASK_NUMBER:
    answer.value = prompt_for_life_total(0, ask->text, ask->value[0]);
    break;
  case ASK_COLOR:
    answer.value = choose_a_color_dialog(0, ask->text, ask->value[0], ask->value[1], (unsigned)ask->value[2]);
    break;
  case ASK_CARD:
    answer.value = (int32_t)show_selectable_cardlist(ask->cards, ask->has_extra ? ask->extra : NULL, count,
                                                     ask->title, (unsigned)ask->value[1], ask->text);
    break;
  case ASK_LIBRARY:
    answer.value = show_cardlist(ask->cards, 0, 0, count, ask->title, (unsigned)ask->value[1], ask->text);
    break;
  case ASK_DAMAGE:
    answer.value = (int32_t)show_damage_assignment_cardlist(ask->cards, ask->extra, count, ask->title,
                                                            ask->value[1], ask->text);
    break;
  }
  if (g_duel_main_window_closing != 0)
    return 0;
  /* If the link dropped while the player thought, the host asks again. */
  s_given = answer;
  online_link_send(MSG_ANSWER, &answer, sizeof(answer));
  note("answered %u: %d / %d %d %d", (unsigned)answer.id, (int)answer.value, answer.result.selection_code,
       answer.result.target_player, answer.result.target_card);
  return 1;
}

int online_spike_run_guest(void)
{
  uint8_t type;
  uint32_t size, raw;
  mz_ulong length;
  int state, greeted = 0, drawn = 0, reason = -1;
  Uint64 again_at = 0;

  note("guest screen: this game runs no rules from here on");
  memset(&s_given, 0, sizeof(s_given));
  set_waiting(ONLINE_GUEST_WAITS_TO_START);
  /* Kept until the duel ends or is left, so that it can be joined again. */
  if (s_chosen == 2)
    write_word("joined.room", s_code);
  while (pump())
  {
    if (s_waiting && s_stop_waiting)
    {
      note("left the duel");
      write_word("joined.room", NULL);
      set_waiting(ONLINE_NOT_WAITING);
      return DUEL_NOT_OURS;
    }
    if (!link_is_back(&again_at))
      continue;
    state = online_link_poll();
    if (state > 0 && !greeted)
    {
      Greeting greeting;
      greeting.hello = describe_this_build();
      memcpy(greeting.deck, s_deck, sizeof(greeting.deck));
      if (online_link_send(MSG_HELLO, &greeting, sizeof(greeting)))
      {
        greeted = 1;
        note("connected, %u cards", (unsigned)greeting.hello.card_count);
      }
    }
    if (state > 0)
      state = online_link_receive(&type, s_packed, s_packed_capacity, &size);
    if (state == ONLINE_PEER_LEFT)
    {
      greeted = 0;
      if (drawn)
        set_waiting(ONLINE_HOST_DROPPED);
      continue;
    }
    if (state < 0)
    {
      note("connection lost");
      again_at = SDL_GetTicks() + RETRY_MS;
      greeted = 0;
      if (drawn)
        set_waiting(ONLINE_RECONNECTING);
      continue;
    }
    if (state == 0)
      continue;
    if (type == MSG_STATE && size > sizeof(raw))
    {
      memcpy(&raw, s_packed, sizeof(raw));
      length = sizeof(View);
      if (raw != sizeof(View) ||
          mz_uncompress((unsigned char *)&s_view, &length, s_packed + sizeof(raw), size - sizeof(raw)) != MZ_OK ||
          length != sizeof(View) || !view_is_sound(&s_view))
      {
        note("the host sent a state this game cannot draw");
        break;
      }
      apply_view(&s_view);
      drawn = 1;
      set_waiting(ONLINE_NOT_WAITING);
      note("drew state, %u bytes; life %d / %d", (unsigned)size, g_life[0], g_life[1]);
    }
    else if (type == MSG_ASK && size == sizeof(s_ask))
    {
      memcpy(&s_ask, s_packed, sizeof(s_ask));
      if (!ask_is_sound(&s_ask))
      {
        note("the host asked something this game cannot show");
        break;
      }
      if (!answer_ask(&s_ask))
        break;
    }
    else if (type == MSG_NOTICE && size == sizeof(Notice))
    {
      Notice notice;
      memcpy(&notice, s_packed, sizeof(notice));
      show_notice(&notice);
    }
    else if (type == MSG_END)
    {
      reason = size == 1 ? s_packed[0] : 0;
      break;
    }
  }
  note("duel over (%d)", reason);
  set_waiting(ONLINE_NOT_WAITING);
  /* Closed from this side: the duel may still be going. */
  if (g_duel_main_window_closing != 0)
    return DUEL_NOT_OURS;
  write_word("joined.room", NULL);
  MessageBoxA((HWND)g_duel_window_hwnd,
              reason == END_COMPUTER   ? "The computer is playing your seat now."
              : reason == END_VERSIONS ? "Your two games are different versions."
              : reason == END_YOU_WON  ? "You won."
              : reason == END_YOU_LOST ? "You lost."
              : reason == END_DRAW     ? "The duel is a draw."
              : reason == END_DECK     ? "The host could not use your deck."
                                       : "The host has ended the duel.",
              "Online duel", MB_OK);
  return DUEL_NOT_OURS;
}
