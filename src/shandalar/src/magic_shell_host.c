/*
 * Host for Magic Duel: Magic.exe's original shell (src/magic/src/main.c and
 * magic_shell_*.c) on the Shandalar duel engine and the SDL3 Win32 shim.
 *
 * Shandalar's WinMain prepares the graphics page, sound and UI timer that the
 * duel engine relies on; Magic.exe's WinMain does not. Do that here, then run
 * the shell's own WinMain.
 */
#include "platform/winuser_compat.h"
#include <stdlib.h>
#include "platform/legacy_io.h"
#include "defs.h"
#include "shandalar.h"
#include "shandalar_internal.h"
#include "magic/src/global_duel_ui_ids.h"
#include "magic/src/global_state.h"
#include "magic/src/duel_engine.h"
#include "magic/src/shared_startup.h"
#include "deckdll/src/magsnd.h"
#include "deckdll/src/drm.h"
#include "platform/winuser_imgui_bridge.h"
#include "platform/user_settings.h"
#include "cardartlib/src/palette.h"

extern char global_base_directory[0x105];
void set_global_base_directory(char *path);
void magic_shell_register_resources(void);
void magic_shell_register_dialogs(void);
int WINAPI magic_shell_WinMain(HINSTANCE instance, HINSTANCE previous, PSTR command_line,
                               int show);
void shandalar_host_begin_duel(void);
void shandalar_host_end_duel(void);

SDL_Window *shandalar_host_sdl_window(void);

/* Magic.exe takes the screen's size (GetSystemMetrics) for its shell and
 * duel windows, so under Windows or Wine it lays out at the desktop
 * resolution, with Manalink's card sizes scaling to it. Use the display's
 * usable area the same way; SHANDALAR_DUEL_RESOLUTION=WxH picks a size
 * (e.g. 1024x768, the original). */
static void choose_screen_size(int *width, int *height)
{
  const char *setting = SDL_getenv("SHANDALAR_DUEL_RESOLUTION");
  SDL_Window *window = shandalar_host_sdl_window();
  SDL_Rect usable;
  int w = 0x400;
  int h = 0x300;
#ifdef SHANDALAR_MOBILE
  /* A device's pixels are small: keep the original height, which makes text
   * and cards readable, and use the display's full width. */
  if (!setting && SDL_GetDisplayBounds(SDL_GetDisplayForWindow(window), &usable) &&
      usable.w > 0 && usable.h > 0) {
    /* Landscape, even if the device was held upright at the start. */
    const int full = h * SDL_max(usable.w, usable.h) / SDL_min(usable.w, usable.h);
    /* Wider than 16:9, the pages' labels run into each other. */
    w = SDL_clamp(full, w, h * 16 / 9);
  } else
#endif
  if (setting && SDL_sscanf(setting, "%dx%d", &w, &h) == 2 && w >= 640 && h >= 480) {
    /* as given */
  } else if (window &&
             SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &usable)) {
    int top = 0, left = 0, bottom = 0, right = 0;
    SDL_GetWindowBordersSize(window, &top, &left, &bottom, &right);
    w = usable.w - left - right;
    h = usable.h - top - bottom;
    if (w < 0x400 || h < 0x300) {
      w = 0x400; /* smaller displays scale the original size down */
      h = 0x300;
    }
  }
  *width = w & ~1;
  *height = h & ~1;
}

/* Screens with far more pixels than the game get its windows drawn at twice
 * its pixels: text and cards as sharp as the screen, not stretched from the
 * game's size. Phones and tablets; SHANDALAR_GDI_SCALE=1 or 2 chooses
 * anywhere. */
static void choose_window_scale(SDL_Window *window, int height)
{
  const char *setting = SDL_getenv("SHANDALAR_GDI_SCALE");
  int scale = 1;
#ifdef SHANDALAR_MOBILE
  int pixel_width = 0;
  int pixel_height = 0;
  if (window && SDL_GetWindowSizeInPixels(window, &pixel_width, &pixel_height) && height > 0 &&
      SDL_min(pixel_width, pixel_height) >= height * 5 / 4)
    scale = 2;
#else
  (void)window;
  (void)height;
#endif
  if (setting && *setting)
    scale = SDL_atoi(setting);
  shandalar_gdi_set_window_scale(scale);
  SDL_Log("Magic Duel: drawing at %dx", shandalar_gdi_window_scale());
}

/* ---- A duel on the whole screen ----------------------------------------------
 * The menus keep to 16:9 (wider, their labels run into each other), but a
 * duel's board can use a phone's full width: room for bigger cards in hand
 * beside the lands. The setting "WideDuel" (on unless 0) chooses. */
SDL_Renderer *shandalar_host_sdl_renderer(void);
void shandalar_settings_ui_install(void);
void shandalar_settings_duel_ended(void);
extern void (*g_duel_screen_hook)(int in_duel);
extern BITMAPINFO g_duel_backbuffer_bmi;
extern int g_duel_network_flags;
int manalinkeh_debug_menu_wanted(void);
void checked_DeleteDC_DeleteObject(HDC dc, HGDIOBJ obj);

static int g_menu_width;      /* the menus' screen width */
static void choose_wide_duel_width(int width, int height);
static int g_wide_duel_width; /* the display's full width, or 0: not wider */

int shandalar_host_wide_duel_width(void)
{
  return g_wide_duel_width;
}

static void set_screen_width(int width)
{
  const int height = global_screen_height;
  if (width <= 0 || width == global_screen_width)
    return;
  SDL_Log("Magic Duel: %dx%d screen", width, height);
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

/* When the setting changes during a duel. */
void shandalar_host_apply_duel_screen(void)
{
  if (g_duel_window_hwnd && IsWindow(g_duel_window_hwnd))
    set_screen_width(wide_duel_wanted() ? g_wide_duel_width : g_menu_width);
}

static void duel_screen_hook(int in_duel)
{
  if (in_duel) {
    /* Manalink's debug menu: phones have no F12 to turn it on with. */
    if ((g_duel_network_flags & 2) == 0 && manalinkeh_debug_menu_wanted())
      g_duel_cheats_state = 1;
    choose_wide_duel_width(g_menu_width, global_screen_height);
    set_screen_width(wide_duel_wanted() ? g_wide_duel_width : g_menu_width);
  } else {
    set_screen_width(g_menu_width);
    shandalar_settings_duel_ended();
  }
}

/* The width a duel can take: the display's, less what its cutouts (a phone's
 * camera island, at one side in landscape) keep from the game. */
static void choose_wide_duel_width(int width, int height)
{
#ifdef SHANDALAR_MOBILE
  SDL_Window *window = shandalar_host_sdl_window();
  int window_w = 0;
  int window_h = 0;
  SDL_Rect safe;
  g_wide_duel_width = 0;
  if (window && SDL_GetWindowSize(window, &window_w, &window_h) && window_w > 0 &&
      window_h > 0 && SDL_GetWindowSafeArea(window, &safe)) {
    const int long_side = SDL_max(window_w, window_h);
    const int short_side = SDL_min(window_w, window_h);
    /* Held upright, the island is at the top; in landscape it is at a side,
     * and either side, as the phone turns: keep clear of both. */
    const int inset = window_w >= window_h
                          ? SDL_max(safe.x, window_w - safe.x - safe.w)
                          : SDL_max(safe.y, window_h - safe.y - safe.h);
    const int full = (height * (long_side - 2 * inset) / short_side) & ~1;
    if (full > width + 32)
      g_wide_duel_width = full;
  }
#else
  (void)width;
  (void)height;
#endif
}

int manalinkeh_CardTypeFromID(int csvid);
int card_dummy(int player, int card, event_t event);

/* A card the engine has its own rules code for (not a placeholder). */
static int shell_card_has_rules(int csvid)
{
  const int iid = csvid >= 0 ? manalinkeh_CardTypeFromID(csvid) : -1;
  if (iid < 0 || iid >= g_card_count || global_cards_data[iid].id != csvid)
    return 0;
  return global_cards_data[iid].code_pointer != NULL &&
         global_cards_data[iid].code_pointer != card_dummy;
}

static void init_duel_host(HINSTANCE instance)
{
  SDL_Window *window = shandalar_host_sdl_window();
  int width;
  int height;

  g_frontbuffer_direct_blit_enabled = 0;
  g_app_instance = instance;

  choose_screen_size(&width, &height);
  SDL_Log("Magic Duel: %dx%d screen", width, height);
  choose_window_scale(window, height);
  shandalar_win32_set_desktop_size(width, height);
  if (window) {
    SDL_SetWindowSize(window, width, height);
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
  }
  global_screen_width = width;
  global_screen_height = height;
  g_menu_width = width;
  choose_wide_duel_width(width, height);
  g_duel_screen_hook = duel_screen_hook;
  CreateGraphicsPage(0, global_screen_width, global_screen_height, -1);
  g_page0_window_bounds->max_x = global_screen_width - 1;
  g_page0_window_bounds->max_y = global_screen_height - 1;
  global_main_hdc = GetDC(NULL);
  g_graphics_pages[0]->hTempDC = global_main_hdc;
  SelectPalette(g_graphics_pages[0]->hTempDC, g_graphics_pages[0]->hPalette, FALSE);
  RealizePalette(g_graphics_pages[0]->hTempDC);
  SetStretchBltMode(g_graphics_pages[0]->hTempDC, 3);

  InitializeSoundPresenceState();

  timeBeginPeriod(g_timer_resolution_ms);
  g_timer_event_handle = timeSetEvent(g_timer_period_ms, g_timer_resolution_ms,
                                      (LPTIMECALLBACK)UiTimerTickCallback, 0, 1);
  atexit(ShutdownUiTimer);

  /* The shell's WinMain initializes this lock itself. */
  g_shared_startup_lock_initialized = 1;
}

int magic_shell_port_main(HINSTANCE instance, int show, int argc, char **argv)
{
  char command_line[256] = "";
  int result;
  int i;

  /* Magic.exe accepts "/start G N" to open duel group G, choice N. */
  for (i = 1; i < argc; ++i) {
    if (argv[i][0] != '/')
      continue;
    SDL_strlcat(command_line, argv[i], sizeof(command_line));
    SDL_strlcat(command_line, " ", sizeof(command_line));
  }

  srand(GetTickCount());
  set_global_base_directory(global_base_directory);
  _chdir(global_base_directory);
  InitializeDuelUiGlobalIds();
  magic_shell_register_resources();
  magic_shell_register_dialogs();
  init_duel_host(instance);
  /* The shell, like the duel, is made of Win32 windows: present them with the
   * duel's UI host for the whole session. */
  shandalar_host_begin_duel();
  shandalar_settings_ui_install();
  /* Magic.exe's screens expect the classic Windows controls. */
  shandalar_win32_imgui_set_classic_controls(1);
  /* Manalink's debug menu: F12 in a duel, no expansion check. */
  g_duel_manalink_debug_menu = 1;
  /* Manalink's Magic.exe draws cards in play with ManalinkEh: counters of
   * every kind (charge, loyalty, ...) and its other card overlays. */
  g_duel_manalink_card_drawing = 1;
  /* Manalink's start of game and its config.txt options. */
  g_duel_manalink_rules = 1;
  /* Manalink's deck lists offer every deck whose cards are coded, not only
   * decks made of the original game's first 1024 cards. */
  g_drm_database_cards_available = 1;
  g_drm_card_has_rules = shell_card_has_rules;
  result = magic_shell_WinMain(instance, NULL, command_line, show);
  shandalar_host_end_duel();
  return result;
}
