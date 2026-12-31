/* The Touch duel screen; see duel_touch.h. The windows are the classic screen's
 * own, so the engine hears the same clicks; only their places, and how the hand
 * is drawn, differ. */
#include <windows.h>

#include "defs.h"
#include "magic/src/duel_engine.h"
#include "magic/src/duel_touch.h"
#include "magic/src/game_support.h"
#include "magic/src/global_state.h"
#include "platform/user_settings.h"

extern HWND g_duel_card_preview_window_hwnd;
extern HWND g_duel_prompt_context_hwnd;
extern HWND g_duel_help_owner_hwnd;                  /* the opponent's territory */
extern HWND g_duel_player_battlefield_window_hwnd;   /* your territory */
extern HWND g_duel_opponent_battlefield_window;      /* the phase bar */
extern HWND g_duel_player_battlefield_window;        /* the combat phase bar */
extern HWND g_duel_full_card_window_hwnd;            /* your hand */
extern HWND g_duel_life_window_hwnd;                 /* the opponent's hand */
extern HWND g_duel_life_status_window_1_hwnd;        /* your life */
extern HWND g_duel_life_status_window_2_hwnd;        /* the opponent's life */
extern HWND g_duel_main_window_hwnd;                 /* your library */
extern HWND g_duel_status_window_hwnd;               /* the opponent's library */
extern HWND g_duel_player_graveyard_window_hwnd;     /* your graveyard */
extern HWND g_phasebar_your_untap_window_hwnd;       /* the opponent's graveyard */
extern HWND g_duel_active_popup_window;              /* your mana */
extern HWND g_duel_last_active_window;               /* the opponent's mana */
extern HWND g_duel_player_face_window_hwnd;
extern HWND g_duel_opponent_face_window_hwnd;
extern HWND g_duel_player_chat_window_hwnd;
extern HWND global_opponent_chat_hwnd;

extern int g_showlist_smallcard_width;
extern int g_showlist_smallcard_height;
extern int g_duel_selected_card_window;
extern int g_hand_card_windows_long_offset;
extern int g_hand_card_count_long_offset;
extern int g_duel_window_userdata_player_offset;
extern int g_duel_window_userdata_card_offset;
extern int g_damage_display_internal_card_id;

void set_duel_prompt_context(HWND hwnd, char *prompt, unsigned int mode);
void get_current_duel_selection(int *selected_player, int *selected_card);
int get_displayed_card_type(int player, int card);
int count_hidden_battlefield_descendants_for_card(HWND hwnd, int *player_and_card);
HWND get_card_window_hidden_flag(HWND hwnd);
int get_displayed_card_internal_id(int player, int card);
card_id_t get_displayed_card_id(int player, int card);

static int g_active;
/* The duel window. The first layout comes while it is still being made, before
 * the engine's own handle for it is set. */
static HWND g_main;
static int g_other_stops;
static HWND g_raised; /* the half-tucked card that stands up */
static POINT g_classic_hand[2];

int duel_touch_wanted(void)
{
  return shandalar_user_setting_int("DuelScreen", 0) == 1;
}

int duel_touch_hand_style(void)
{
  const int style = shandalar_user_setting_int("TouchHand", DUEL_TOUCH_HAND_HALF);
  return style == DUEL_TOUCH_HAND_FULL || style == DUEL_TOUCH_HAND_TILES ? style
                                                                         : DUEL_TOUCH_HAND_HALF;
}

int duel_touch_active(void) { return g_active; }

/* ---- Sizes, from the screen's height ----------------------------------------- */

typedef struct {
  int width, height;
  int left;        /* the column of players and the enlarged card */
  int bar;         /* the phase bar */
  int panel;       /* one player's life, piles and mana */
  int prompt;      /* the prompt with Done */
  int card_w, card_h; /* in hand */
  int big_w, big_h;   /* a half-tucked card standing up */
  int hand;        /* the hand's strip */
} touch_sizes_t;

static void touch_sizes(touch_sizes_t *s)
{
  RECT client = {0, 0, 0, 0};
  int height;
  GetClientRect(g_main, &client);
  s->width = client.right;
  s->height = height = client.bottom;
  s->left = min(s->width / 4, height * 16 / 9 / 4);
  s->bar = height * 72 / 768;
  s->panel = height * 140 / 768;
  s->prompt = height * 150 / 768;
  s->big_w = height * 168 / 768;
  s->big_h = s->big_w * 368 / 240; /* the enlarged card's shape */
  switch (duel_touch_hand_style()) {
  case DUEL_TOUCH_HAND_FULL:
    s->card_w = height * 148 / 768;
    s->card_h = s->card_w * 368 / 240;
    s->hand = s->card_h + 8;
    break;
  case DUEL_TOUCH_HAND_TILES:
    s->card_w = s->card_h = height * 150 / 768;
    s->hand = s->card_h + 10;
    break;
  default:
    s->card_w = height * 148 / 768;
    s->card_h = s->card_w * 368 / 240;
    s->hand = s->card_h * 60 / 100 + 6;
    break;
  }
}

/* ---- The hand ---------------------------------------------------------------- */

int duel_touch_is_hand(HWND hand)
{
  /* After a duel the handles here are old until the next one's first layout. */
  return g_active && hand && hand == g_duel_full_card_window_hwnd && IsWindow(g_main);
}

static void set_unclipped(HWND card, int unclipped)
{
  const LONG style = GetWindowLongA(card, GWL_EXSTYLE);
  SetWindowLongA(card, GWL_EXSTYLE, unclipped ? style | WS_EX_SHANDALAR_UNCLIPPED
                                              : style & ~WS_EX_SHANDALAR_UNCLIPPED);
}

void duel_touch_hand_layout(HWND hand)
{
  touch_sizes_t s;
  HWND *cards = (HWND *)GetWindowLongPtrA(hand, g_hand_card_windows_long_offset);
  const int count = GetWindowLongA(hand, g_hand_card_count_long_offset);
  POINT at;
  int strip, step, first, i, width, height, top;
  int raised_x = 0;
  int raised = -1;

  if (!cards)
    return;
  touch_sizes(&s);
  strip = s.width - s.left;
  at.x = s.left;
  at.y = s.height - s.hand;
  ClientToScreen(g_main, &at);
  SetWindowPos(hand, (HWND)0, at.x, at.y, strip, s.hand, SWP_NOZORDER);

  /* Side by side. Many cards are first made a little smaller, so that costs and
   * toughness stay in sight, and only then close up over each other. */
  width = s.card_w;
  if (count > 0)
    width = max(s.card_w * 3 / 4, min(width, (strip - 12 - 6 * (count - 1)) / count));
  height = duel_touch_hand_style() == DUEL_TOUCH_HAND_TILES ? width : width * 368 / 240;
  top = duel_touch_hand_style() == DUEL_TOUCH_HAND_HALF ? 4 : s.hand - height - 4;
  step = width + 6;
  if (count > 1)
    step = min(step, (strip - width - 12) / (count - 1));
  first = (strip - (width + step * (count > 0 ? count - 1 : 0))) / 2;

  for (i = 0; i < count; i++) {
    const int x = first + i * step;
    if (cards[i] == g_raised && duel_touch_hand_style() == DUEL_TOUCH_HAND_HALF) {
      raised = i;
      raised_x = max(0, min(strip - s.big_w, x - (s.big_w - width) / 2));
      continue;
    }
    set_unclipped(cards[i], 0);
    SetWindowPos(cards[i], (HWND)0, x, top, width, height, SWP_NOZORDER);
    BringWindowToTop(cards[i]); /* each over the one to its left */
    InvalidateRect(cards[i], NULL, FALSE);
  }
  if (raised >= 0) {
    set_unclipped(cards[raised], 1);
    SetWindowPos(cards[raised], (HWND)0, raised_x, s.hand - s.big_h - 4, s.big_w, s.big_h,
                 SWP_NOZORDER);
    BringWindowToTop(cards[raised]);
    InvalidateRect(cards[raised], NULL, FALSE);
  } else {
    g_raised = (HWND)0;
  }
  InvalidateRect(hand, NULL, TRUE);
}

void duel_touch_place_other_hand(HWND hand)
{
  RECT rect, client;
  POINT at;
  touch_sizes_t s;
  if (!g_active || hand != g_duel_life_window_hwnd)
    return;
  touch_sizes(&s);
  GetClientRect(g_main, &client);
  GetWindowRect(hand, &rect);
  at.x = client.right - (rect.right - rect.left) - 6;
  at.y = s.bar + 4;
  ClientToScreen(g_main, &at);
  SetWindowPos(hand, (HWND)0, at.x, at.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

void duel_touch_hand_paint(HWND hand)
{
  PAINTSTRUCT paint;
  RECT rect;
  HDC dc = BeginPaint(hand, &paint);
  HBRUSH brush;
  if (!dc)
    return;
  GetClientRect(hand, &rect);
  brush = CreateSolidBrush(RGB(34, 30, 26));
  FillRect(dc, &rect, brush);
  DeleteObject(brush);
  rect.bottom = 2;
  brush = CreateSolidBrush(RGB(224, 186, 92));
  FillRect(dc, &rect, brush);
  DeleteObject(brush);
  EndPaint(hand, &paint);
}

void duel_touch_hover(HWND card)
{
  HWND hand = GetParent(card);
  if (!duel_touch_is_hand(hand) || duel_touch_hand_style() != DUEL_TOUCH_HAND_HALF ||
      card == g_raised)
    return;
  g_raised = card;
  duel_touch_hand_layout(hand);
  SetTimer(hand, DUEL_TOUCH_TIMER, 150, (TIMERPROC)0);
}

/* The raised card goes down when the pointer is no longer on it. A finger
 * leaves the pointer where it lifted, so it stays up until the next touch. */
void duel_touch_hand_timer(HWND hand)
{
  POINT pointer;
  RECT rect;
  if (g_raised && IsWindow(g_raised) && GetParent(g_raised) == hand) {
    GetCursorPos(&pointer);
    if (GetWindowRect(g_raised, &rect) && PtInRect(&rect, pointer))
      return;
  }
  g_raised = (HWND)0;
  KillTimer(hand, DUEL_TOUCH_TIMER);
  if (duel_touch_is_hand(hand))
    duel_touch_hand_layout(hand);
}

int duel_touch_card_face(HWND card, RECT *shown)
{
  HWND hand = GetParent(card);
  RECT hand_rect, card_rect, other;
  HWND *cards;
  int count, i;
  if (!duel_touch_is_hand(hand) || duel_touch_hand_style() == DUEL_TOUCH_HAND_TILES)
    return 0;
  GetWindowRect(hand, &hand_rect);
  GetWindowRect(card, &card_rect);
  SetRect(shown, 0, 0, card_rect.right - card_rect.left,
          min(card_rect.bottom, hand_rect.bottom) - card_rect.top);
  cards = (HWND *)GetWindowLongPtrA(hand, g_hand_card_windows_long_offset);
  count = GetWindowLongA(hand, g_hand_card_count_long_offset);
  for (i = 0; card != g_raised && i + 1 < count; i++) /* under the next one? */
    if (cards[i] == card && cards[i + 1] != g_raised) {
      GetWindowRect(cards[i + 1], &other);
      if (other.left > card_rect.left)
        shown->right = min(shown->right, other.left - card_rect.left);
    }
  return 1;
}

/* ---- Cards in play ------------------------------------------------------------
 * Two rows a side, creatures toward the middle of the board. In front,
 * creatures from the left and planeswalkers from the right; behind them, lands
 * from the left and other permanents from the right. Cards of one name stand
 * together. Each of the four keeps to its own part of the row: a full one
 * closes up, never over another. */

enum { ZONE_CREATURES, ZONE_WALKERS, ZONE_LANDS, ZONE_OTHERS, ZONES };
#define ZONE_MAX 80

typedef struct {
  int count;
  HWND card[ZONE_MAX];
  int id[ZONE_MAX];     /* which card it is, to group by name */
  int above[ZONE_MAX];  /* attachments that peek out over it */
} zone_t;

/* Beside the cards already of that name; else last. Creatures differ too much
 * from each other (counters, damage) to be worth gathering. */
static void zone_add(zone_t *zone, HWND card, int id, int above, int gather)
{
  int at = zone->count, i;
  if (zone->count >= ZONE_MAX)
    return;
  if (gather)
    for (i = zone->count - 1; i >= 0; --i)
      if (zone->id[i] == id) {
        at = i + 1;
        break;
      }
  for (i = zone->count; i > at; --i) {
    zone->card[i] = zone->card[i - 1];
    zone->id[i] = zone->id[i - 1];
    zone->above[i] = zone->above[i - 1];
  }
  zone->card[at] = card;
  zone->id[at] = id;
  zone->above[at] = above;
  zone->count++;
}

/* The width the zone would like: cards of one name side by side, with a space
 * before the next name. */
static int zone_width(const zone_t *zone, int size, int within, int between)
{
  int width = size, i;
  if (!zone->count)
    return 0;
  for (i = 1; i < zone->count; ++i)
    width += zone->id[i] == zone->id[i - 1] ? within : between;
  return width;
}

/* Places the zone in span pixels from left; right-aligned when from_right. Too
 * wide, the cards of one name stack first, then everything closes up. */
static void zone_place(HWND territory, const zone_t *zone, int left, int span, int y, int size,
                       int gather, int from_right)
{
  const int between = gather ? size + size * 28 / 100 : size + 8;
  const int stacked = size * 30 / 100;
  int within = size + 2;
  int same = 0, width, i, x = 0;
  if (!zone->count)
    return;
  for (i = 1; i < zone->count; ++i)
    same += zone->id[i] == zone->id[i - 1];
  width = zone_width(zone, size, within, between);
  if (width > span && same > 0) {
    within = max(stacked, within - (width - span + same - 1) / same);
    width = zone_width(zone, size, within, between);
  }
  if (from_right)
    left += span - min(width, span);
  for (i = 0; i < zone->count; ++i) {
    int at, top = y;
    if (i > 0)
      x += zone->id[i] == zone->id[i - 1] ? within : between;
    at = width > span && width > size ? x * max(0, span - size) / (width - size) : x;
    if (zone->above[i] > 0) /* room for what hangs on it */
      top = max(top, zone->above[i] * g_duel_selected_card_window + 2);
    SetWindowPos(zone->card[i], (HWND)0, left + at, top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    BringWindowToTop(zone->card[i]); /* each over the one to its left */
  }
  for (i = 0; i < zone->count; ++i)
    SendMessageA(territory, 0x410, (WPARAM)zone->card[i], 0); /* its attachments */
}

/* One row: a zone from each end, each as wide as it needs while both fit. */
static void row_place(HWND territory, const zone_t *left, const zone_t *right, int width, int y,
                      int size, int gather)
{
  const int gap = size * 35 / 100;
  const int want_left = zone_width(left, size, size + 2, gather ? size + size * 28 / 100 : size + 8);
  const int want_right = zone_width(right, size, size + 2, size + size * 28 / 100);
  int room = width - (want_left && want_right ? gap : 0);
  int span_left = room, span_right = room;
  if (want_left && want_right) {
    if (want_left + want_right <= room) {
      span_left = want_left;
      span_right = want_right;
    } else {
      span_left = max(size, room * want_left / (want_left + want_right));
      span_left = min(span_left, room - size);
      span_right = room - span_left;
    }
  }
  zone_place(territory, left, 10, span_left, y, size, gather, 0);
  zone_place(territory, right, 10 + width - span_right, span_right, y, size, 1, 1);
}

void duel_touch_arrange(HWND territory)
{
  static zone_t zones[ZONES];
  const int side = territory == g_duel_player_battlefield_window_hwnd ? 0 : 1;
  const int size = g_showlist_smallcard_width;
  HWND *cards = (HWND *)GetWindowLongPtrA(territory, g_duel_window_userdata_player_offset);
  const int count = GetWindowLongA(territory, g_duel_window_userdata_card_offset);
  RECT client, tab;
  int front, back, front_width, back_width, corner, i;

  if (!g_active || !cards)
    return;
  for (i = 0; i < ZONES; ++i)
    zones[i].count = 0;
  for (i = 0; i < count; ++i) {
    int shown[2] = {-1, -1};
    int id, iid, type, zone;
    if (get_card_window_hidden_flag(cards[i])) /* hangs on another card */
      continue;
    SendMessageA(cards[i], 0x401, (WPARAM)shown, 0);
    id = get_displayed_card_id(shown[0], shown[1]);
    if (id == -1 || id == g_damage_display_internal_card_id)
      continue;
    type = get_displayed_card_type(shown[0], shown[1]);
    iid = get_displayed_card_internal_id(shown[0], shown[1]);
    if (iid >= 0 && (global_cards_data[iid].type & TYPE_ENCHANTMENT) &&
        global_cards_data[iid].cc[2] == 9)
      zone = ZONE_WALKERS;
    else if (type & TYPE_LAND)
      zone = ZONE_LANDS; /* lands that also attack stay with the lands */
    else if (type & TYPE_CREATURE)
      zone = ZONE_CREATURES;
    else
      zone = ZONE_OTHERS;
    zone_add(&zones[zone], cards[i], id,
             count_hidden_battlefield_descendants_for_card(territory, shown),
             zone != ZONE_CREATURES);
  }

  GetClientRect(territory, &client);
  /* Yours is below the opponent's: the middle of the board is its top. */
  front = side == 0 ? 4 : client.bottom - size - 4;
  back = side == 0 ? client.bottom - size - 4 : 4;
  /* Clear of the menu button in the lower right corner and, above the
   * opponent's cards, of the tab for their hand. */
  corner = client.bottom / 6;
  front_width = client.right - 20 - (side == 0 ? 0 : corner);
  back_width = client.right - 20 - corner;
  if (side != 0 && GetWindowRect(g_duel_life_window_hwnd, &tab))
    back_width = client.right - 20 - max(corner, (int)(tab.right - tab.left) + 6);
  row_place(territory, &zones[ZONE_CREATURES], &zones[ZONE_WALKERS], front_width, front, size, 0);
  row_place(territory, &zones[ZONE_LANDS], &zones[ZONE_OTHERS], back_width, back, size, 1);
  InvalidateRect(territory, NULL, FALSE);
}

/* ---- The other windows -------------------------------------------------------- */

int duel_touch_bar_height(void)
{
  touch_sizes_t s;
  if (!g_active)
    return 0;
  touch_sizes(&s);
  return s.bar;
}

int duel_touch_tab_rect(int side, int picture_width, int picture_height, RECT *rect)
{
  touch_sizes_t s;
  POINT at;
  int width, height, divider;
  if (!g_active)
    return 0;
  touch_sizes(&s);
  width = s.height * 72 / 768;
  height = picture_width > 0 ? min(width * 3, width * picture_height / picture_width) : width * 2;
  /* On the line between the two sides: creatures stand left of it and
   * planeswalkers right, so the middle is free. */
  divider = s.bar + (s.height - s.bar - s.hand) / 2;
  at.x = s.left + (s.width - s.left) / 2 + (side ? 4 : -width - 4);
  at.y = divider - height / 2;
  ClientToScreen(g_main, &at);
  SetRect(rect, at.x, at.y, at.x + width, at.y + height);
  return 1;
}

int duel_touch_prompt_rect(RECT *rect)
{
  touch_sizes_t s;
  if (!g_active)
    return 0;
  touch_sizes(&s);
  SetRect(rect, 0, s.height - s.prompt, s.left, s.height);
  return 1;
}

int duel_touch_phase_player(void)
{
  int player = 0;
  int phase = 0;
  get_current_duel_selection(&player, &phase);
  return (player == 1) ^ g_other_stops;
}

void duel_touch_show_other_stops(void) { g_other_stops = !g_other_stops; }

/* A popup is placed on the screen, the others in the duel window. */
static void place_popup(HWND window, int x, int y, int width, int height)
{
  POINT at;
  at.x = x;
  at.y = y;
  ClientToScreen(g_main, &at);
  MoveWindow(window, at.x, at.y, width, height, TRUE);
}

/* One player's life, library, graveyard and mana, from top. */
static void place_panel(const touch_sizes_t *s, int top, HWND life, HWND library, HWND graveyard,
                        HWND mana, HWND face)
{
  const int upper = s->panel * 65 / 100;
  const int life_w = s->left * 52 / 100;
  const int library_w = s->left * 22 / 100;
  MoveWindow(life, 0, top, life_w, upper, TRUE);
  MoveWindow(library, life_w + 2, top, library_w - 4, upper, TRUE);
  MoveWindow(graveyard, life_w + library_w, top, s->left - life_w - library_w, upper, TRUE);
  MoveWindow(mana, 0, top + upper, s->left, s->panel - upper, TRUE);
  MoveWindow(face, 0, top, s->left, s->panel, TRUE);
}

static void move_window_to(HWND window, POINT at)
{
  SetWindowPos(window, (HWND)0, at.x, at.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

void duel_touch_leave(void)
{
  RECT rect;
  if (!g_active)
    return;
  g_active = 0;
  if (g_raised && IsWindow(g_raised))
    set_unclipped(g_raised, 0);
  g_raised = (HWND)0;
  KillTimer(g_duel_full_card_window_hwnd, DUEL_TOUCH_TIMER);
  move_window_to(g_duel_full_card_window_hwnd, g_classic_hand[0]);
  move_window_to(g_duel_life_window_hwnd, g_classic_hand[1]);
  /* The classic screen keeps the prompt's height; give it one. */
  GetClientRect(g_main, &rect);
  SetWindowPos(g_duel_prompt_context_hwnd, (HWND)0, 0, 0, rect.right / 4, rect.bottom / 20,
               SWP_NOMOVE | SWP_NOZORDER);
}

void duel_touch_layout(HWND main)
{
  touch_sizes_t s;
  RECT rect;
  char prompt[200];
  unsigned int buttons;
  int territory, card, preview_w, preview_h, room;

  if (g_main != main) { /* another duel's windows: nothing kept from the last */
    g_main = main;
    g_active = 0;
    g_other_stops = 0;
    g_raised = (HWND)0;
  }
  touch_sizes(&s);
  if (!g_active) {
    GetWindowRect(g_duel_full_card_window_hwnd, &rect);
    g_classic_hand[0].x = rect.left;
    g_classic_hand[0].y = rect.top;
    GetWindowRect(g_duel_life_window_hwnd, &rect);
    g_classic_hand[1].x = rect.left;
    g_classic_hand[1].y = rect.top;
    g_active = 1;
  }

  /* Cards in play small enough for two rows a side, whatever the card size. */
  territory = (s.height - s.bar - s.hand) / 2;
  card = (territory - 18) / 2;
  if (g_showlist_smallcard_width > card) {
    g_showlist_smallcard_width = g_showlist_smallcard_height = card;
    g_duel_selected_card_window = card * 0x21 / 0x118;
  }

  /* The enlarged card, between the two panels. */
  room = s.height - s.prompt - 2 * s.panel - 6;
  preview_w = min(s.left - 8, room * 240 / 368);
  preview_h = preview_w * 368 / 240;
  place_popup(g_duel_card_preview_window_hwnd, (s.left - preview_w) / 2, s.panel + 3, preview_w,
              preview_h);
  GetWindowRect(g_duel_card_preview_window_hwnd, &rect); /* it keeps its shape */
  place_popup(g_duel_card_preview_window_hwnd, (s.left - (rect.right - rect.left)) / 2,
              s.panel + 3 + (room - (rect.bottom - rect.top)) / 2, rect.right - rect.left,
              rect.bottom - rect.top);
  ShowWindow(g_duel_card_preview_window_hwnd, SW_SHOW);

  place_panel(&s, 0, g_duel_life_status_window_2_hwnd, g_duel_status_window_hwnd,
              g_phasebar_your_untap_window_hwnd, g_duel_last_active_window,
              g_duel_opponent_face_window_hwnd);
  place_panel(&s, s.height - s.prompt - s.panel, g_duel_life_status_window_1_hwnd,
              g_duel_main_window_hwnd, g_duel_player_graveyard_window_hwnd,
              g_duel_active_popup_window, g_duel_player_face_window_hwnd);

  MoveWindow(g_duel_opponent_battlefield_window, s.left, 0, s.width - s.left, s.bar, TRUE);
  MoveWindow(g_duel_player_battlefield_window, s.left, 0, s.width - s.left, s.bar, TRUE);
  MoveWindow(g_duel_help_owner_hwnd, s.left, s.bar, s.width - s.left, territory, TRUE);
  SendMessageA(g_duel_help_owner_hwnd, 0x412, 0, 0);
  MoveWindow(g_duel_player_battlefield_window_hwnd, s.left, s.bar + territory, s.width - s.left,
             s.height - s.hand - s.bar - territory, TRUE);
  SendMessageA(g_duel_player_battlefield_window_hwnd, 0x412, 0, 0);

  ShowWindow(global_opponent_chat_hwnd, SW_HIDE);
  ShowWindow(g_duel_player_chat_window_hwnd, SW_HIDE);

  prompt[0] = 0;
  buttons = (unsigned int)SendMessageA(g_duel_prompt_context_hwnd, 0x402, (WPARAM)prompt, 0);
  set_duel_prompt_context(g_duel_prompt_context_hwnd, prompt, buttons);
}
