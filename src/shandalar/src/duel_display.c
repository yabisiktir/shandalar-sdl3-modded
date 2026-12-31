/*
 * How a duel takes the screen, in Magic Duel and in the adventure: drawing at
 * twice the game's pixels where the display has them, and a board as wide as
 * the display.
 *
 * Magic Duel sets this up once, for its whole run. The adventure keeps its own
 * 1024x768 screens as the original drew them, so it takes both only while a
 * duel is on, and puts them back afterwards.
 */
#include "platform/winuser_compat.h"
#include "platform/legacy_io.h"
#include "defs.h"
#include "shandalar.h"
#include "shandalar_internal.h"
#include "magic/src/global_duel_ui_ids.h"
#include "magic/src/global_state.h"
#include "magic/src/duel_engine.h"
#include "magic/src/duel_touch.h"
#include "magic/src/shared_startup.h"
#include "platform/winuser_imgui_bridge.h"
#include "platform/user_settings.h"
#include "cardartlib/src/palette.h"
#include "duel_display.h"

extern void (*g_duel_screen_hook)(int in_duel);
extern BITMAPINFO g_duel_backbuffer_bmi;
extern int g_duel_network_flags;
extern int g_showlist_smallcard_width;
int manalinkeh_debug_menu_wanted(void);
void checked_DeleteDC_DeleteObject(HDC dc, HGDIOBJ obj);

static int g_adventure;
static int g_menu_width;      /* the screen width outside duels */
static int g_wide_duel_width; /* the display's full width, or 0: not wider */

/* Screens with far more pixels than the game get its windows drawn at twice
 * its pixels: text and cards as sharp as the screen, not stretched from the
 * game's size. Phones, tablets and Retina Macs; SHANDALAR_GDI_SCALE=1 or 2
 * chooses anywhere. */
static int wanted_scale(SDL_Window *window, int height)
{
  const char *setting = SDL_getenv("SHANDALAR_GDI_SCALE");
  int scale = 1;
#ifdef SHANDALAR_MOBILE
  int pixel_width = 0;
  int pixel_height = 0;
  if (window && SDL_GetWindowSizeInPixels(window, &pixel_width, &pixel_height) && height > 0 &&
      SDL_min(pixel_width, pixel_height) >= height * 5 / 4)
    scale = 2;
#elif defined(SDL_PLATFORM_MACOS)
  if (window && SDL_GetWindowPixelDensity(window) >= 1.5f)
    scale = 2;
  (void)height;
#else
  (void)window;
  (void)height;
#endif
  if (setting && *setting)
    scale = SDL_atoi(setting);
  return scale;
}

static void set_scale(int scale)
{
  shandalar_gdi_set_window_scale(scale);
  SDL_Log("Duel screen: drawing at %dx", shandalar_gdi_window_scale());
}

/* ---- A duel on the whole screen ----------------------------------------------
 * The menus keep to 16:9 (wider, their labels run into each other) and the
 * adventure to the original's 4:3, but a duel's board can use the full width:
 * room for bigger cards in hand beside the lands. The setting "WideDuel" (on
 * unless 0) chooses. */

/* The width a duel can take: the display's, less what its cutouts (a phone's
 * camera island, at one side in landscape) keep from the game. On a desktop,
 * the adventure's duels follow the shape of the window; Magic Duel already
 * lays everything out over the whole desktop. */
static void choose_wide_duel_width(int width, int height)
{
  SDL_Window *window = shandalar_host_sdl_window();
  int window_w = 0;
  int window_h = 0;
  int full = 0;
  g_wide_duel_width = 0;
  if (!window || !SDL_GetWindowSize(window, &window_w, &window_h) || window_w <= 0 ||
      window_h <= 0)
    return;
#ifdef SHANDALAR_MOBILE
  {
    SDL_Rect safe;
    if (SDL_GetWindowSafeArea(window, &safe)) {
      const int long_side = SDL_max(window_w, window_h);
      const int short_side = SDL_min(window_w, window_h);
      /* Held upright, the island is at the top; in landscape it is at a side,
       * and either side, as the phone turns: keep clear of both. */
      const int inset = window_w >= window_h
                            ? SDL_max(safe.x, window_w - safe.x - safe.w)
                            : SDL_max(safe.y, window_h - safe.y - safe.h);
      full = (height * (long_side - 2 * inset) / short_side) & ~1;
    }
  }
#else
  if (g_adventure)
    full = (height * window_w / window_h) & ~1;
#endif
  if (full > width + 32)
    g_wide_duel_width = full;
}

int shandalar_host_wide_duel_width(void)
{
  return g_wide_duel_width;
}

/* rebuild: make the drawing buffer again even at the same width, for another
 * scale. */
static void set_screen_width(int width, int rebuild)
{
  const int height = global_screen_height;
  if (width <= 0 || (width == global_screen_width && !rebuild))
    return;
  SDL_Log("Duel screen: %dx%d", width, height);
  shandalar_win32_set_desktop_size(width, height);
  global_screen_width = width;
  SDL_SetRenderLogicalPresentation(shandalar_host_sdl_renderer(), width, height,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);
  if (g_duel_window_hwnd && IsWindow(g_duel_window_hwnd)) {
    /* During a duel: it makes its drawing buffer and layout again itself. */
    SendMessageA(g_duel_window_hwnd, WM_DISPLAYCHANGE, (WPARAM)g_display_color_depth,
                 MAKELPARAM(width, height));
  } else {
    /* Between screens: the buffer the duel and the menus draw cards in, as
     * big as the screen. */
    EnterCriticalSection(&g_card_render_lock);
    checked_DeleteDC_DeleteObject(g_shared_offscreen_dc, g_shared_offscreen_bitmap);
    CreateOffscreenDibSectionScaled(width, height, &g_shared_offscreen_dc, &g_duel_backbuffer_bmi,
                                    &g_shared_offscreen_bitmap, &g_shared_offscreen_prev_object,
                                    &g_shared_offscreen_bits, SHANDALAR_WINDOW_SCALE);
    LeaveCriticalSection(&g_card_render_lock);
  }
}

static int wide_duel_wanted(void)
{
  return g_wide_duel_width && shandalar_user_setting_int("WideDuel", 1);
}

void shandalar_host_apply_duel_screen(void)
{
  if (g_duel_window_hwnd && IsWindow(g_duel_window_hwnd))
    set_screen_width(wide_duel_wanted() ? g_wide_duel_width : g_menu_width, 0);
}

/* The hands stay where they were put, counted from the top left: after the
 * screen widens that leaves them stranded in the middle of the board, after it
 * narrows or the cards change size, off it or hanging in the air. So a hand in
 * the right half keeps its distance from the right edge, and one in the lower
 * half its distance from the bottom. */
static int g_from_right[2]; /* -1: that hand keeps its left edge */
static int g_from_bottom[2];

static void hand_windows(HWND hands[2])
{
  hands[0] = g_duel_full_card_window_hwnd;
  hands[1] = g_duel_life_window_hwnd;
}

void shandalar_host_remember_hands(void)
{
  HWND hands[2];
  RECT rect;
  int i;
  hand_windows(hands);
  for (i = 0; i < 2; ++i) {
    g_from_right[i] = -1;
    g_from_bottom[i] = -1;
    if (duel_touch_active() ||
        !hands[i] || !IsWindow(hands[i]) || !GetWindowRect(hands[i], &rect))
      continue;
    if (rect.left + rect.right > global_screen_width)
      g_from_right[i] = SDL_max(0, global_screen_width - rect.right);
    if (rect.top + rect.bottom > global_screen_height)
      g_from_bottom[i] = SDL_max(0, global_screen_height - rect.bottom);
  }
}

static void move_hand(HWND hand, int x, int y)
{
  POINT at;
  at.x = x;
  at.y = y;
  if (GetWindowLongA(hand, GWL_STYLE) & WS_CHILD)
    ScreenToClient(GetParent(hand), &at);
  SetWindowPos(hand, NULL, at.x, at.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

void shandalar_host_restore_hands(void)
{
  const int land_left = global_screen_width - 10 - g_showlist_smallcard_width - 6;
  HWND hands[2];
  RECT rect[2];
  int moved = 0;
  int small;
  int i;
  if (duel_touch_active())
    return;
  hand_windows(hands);
  for (i = 0; i < 2; ++i) {
    int width;
    int height;
    int x;
    int y;
    if (!hands[i] || !IsWindow(hands[i]) || !GetWindowRect(hands[i], &rect[i]))
      return;
    width = rect[i].right - rect[i].left;
    height = rect[i].bottom - rect[i].top;
    x = rect[i].left;
    y = rect[i].top;
    if (g_from_right[i] >= 0)
      x = global_screen_width - g_from_right[i] - width;
    if (g_from_bottom[i] >= 0)
      y = global_screen_height - g_from_bottom[i] - height;
    if (x + width > global_screen_width) /* beside the lands on the right */
      x = land_left - width;
    if (y + height > global_screen_height)
      y = global_screen_height - height;
    x = SDL_max(0, x);
    y = SDL_max(0, y);
    if (x == rect[i].left && y == rect[i].top)
      continue;
    move_hand(hands[i], x, y);
    GetWindowRect(hands[i], &rect[i]);
    moved = 1;
  }
  /* Brought to the same place, one would hide the other: the shorter (the
   * opponent's, shut to its title) goes to the left. */
  small = rect[0].bottom - rect[0].top < rect[1].bottom - rect[1].top ? 0 : 1;
  if (moved && rect[0].left < rect[1].right && rect[1].left < rect[0].right &&
      rect[0].top < rect[1].bottom && rect[1].top < rect[0].bottom)
    move_hand(hands[small],
              SDL_max(0, rect[1 - small].left - (rect[small].right - rect[small].left) - 6),
              rect[small].top);
}

static void duel_screen_hook(int in_duel)
{
  if (in_duel) {
    if (g_adventure) {
      g_menu_width = global_screen_width;
      /* Chosen each time: the window can have changed since the last duel. */
      set_scale(wanted_scale(shandalar_host_sdl_window(), global_screen_height));
      shandalar_settings_ui_install(1);
    } else if ((g_duel_network_flags & 2) == 0 && manalinkeh_debug_menu_wanted()) {
      /* Manalink's debug menu: phones have no F12 to turn it on with. */
      g_duel_cheats_state = 1;
    }
    choose_wide_duel_width(g_menu_width, global_screen_height);
    set_screen_width(wide_duel_wanted() ? g_wide_duel_width : g_menu_width, g_adventure);
  } else {
    if (g_adventure)
      shandalar_gdi_set_window_scale(1);
    set_screen_width(g_menu_width, g_adventure);
    shandalar_settings_duel_ended();
    if (g_adventure)
      shandalar_settings_ui_remove();
  }
}

void shandalar_duel_display_start(SDL_Window *window, int width, int height)
{
  g_adventure = 0;
  set_scale(wanted_scale(window, height));
  g_menu_width = width;
  choose_wide_duel_width(width, height);
  g_duel_screen_hook = duel_screen_hook;
}

void shandalar_adventure_display_start(void)
{
  g_adventure = 1;
  g_wide_duel_width = 0;
  g_duel_screen_hook = duel_screen_hook;
  /* Manalink's Magic.exe draws cards in play with ManalinkEh: counters of
   * every kind (charge, loyalty, ...) and its other card overlays. */
  g_duel_manalink_card_drawing = 1;
}

void shandalar_duel_display_stop(void)
{
  g_duel_screen_hook = NULL;
  g_wide_duel_width = 0;
  g_duel_manalink_card_drawing = 0;
  shandalar_gdi_set_window_scale(1);
}
