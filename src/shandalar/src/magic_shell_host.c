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
#include "platform/winuser_imgui_bridge.h"

extern char global_base_directory[0x105];
void set_global_base_directory(char *path);
void magic_shell_register_resources(void);
int WINAPI magic_shell_WinMain(HINSTANCE instance, HINSTANCE previous, PSTR command_line,
                               int show);
void shandalar_host_begin_duel(void);
void shandalar_host_end_duel(void);

static void init_duel_host(HINSTANCE instance)
{
  g_frontbuffer_direct_blit_enabled = 0;
  g_app_instance = instance;

  global_screen_width = 0x400;
  global_screen_height = 0x300;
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
  init_duel_host(instance);
  /* The shell, like the duel, is made of Win32 windows: present them with the
   * duel's UI host for the whole session. */
  shandalar_host_begin_duel();
  /* Magic.exe's screens expect the classic Windows controls. */
  shandalar_win32_imgui_set_classic_controls(1);
  /* Manalink's debug menu: F12 in a duel, no expansion check. */
  g_duel_manalink_debug_menu = 1;
  result = magic_shell_WinMain(instance, NULL, command_line, show);
  shandalar_host_end_duel();
  return result;
}
