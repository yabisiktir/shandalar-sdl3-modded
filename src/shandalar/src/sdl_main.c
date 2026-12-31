#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "drawcardlib/src/pic.h"
#include "facemaker/src/facemaker_types.h"
#include "deck/src/deck_imgui_interaction.h"
#include "magic/src/global_state.h"
#include "platform/asset_manager.h"
#include "platform/mod_overlay.h"
#include "platform/gdi_compat.h"
#include "platform/winuser_compat.h"
#include "platform/winuser_imgui_bridge.h"
#include "platform/winuser_sdl_compositor.h"
#include "statwin/statwin.h"
#include "shandalar_internal.h"
#include "adventure_imgui.h"
#include "duel_display.h"

#ifdef SHANDALAR_MOBILE
#include <SDL3/SDL_main.h> /* main() is called by SDL's activity */
#include "mobile_host.h"
#include "game_report.h"
#define SDL_PollEvent shandalar_mobile_poll_event
/* All the screen's pixels: without HIGH_PIXEL_DENSITY iOS draws at a third
 * of them and stretches that. */
#define GAME_WINDOW_FLAGS (SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY)
#elif defined(__APPLE__)
/* A Retina screen's own pixels, not half of them doubled by macOS. */
#define GAME_WINDOW_FLAGS (SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY)
#else
#define GAME_WINDOW_FLAGS SDL_WINDOW_RESIZABLE
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

EM_JS(void, load_shandalar_asset_bundle, (), {
  if (Module['shandalarAssetBundlePromise']) return;
  const bundleUrl = Module.locateFile
    ? Module.locateFile("shandalar-assets.js")
    : "./shandalar-assets.js";
  Module['shandalarAssetBundlePromise'] = import(bundleUrl)
    .then((bundle) => {
      const bundleModule = Object.create(Module);
      bundleModule.setStatus = () => {};
      const createDataFile = Module.FS_createDataFile;
      bundleModule.FS_createDataFile = (parent, name, ...args) => {
        const path = name ? `${parent}/${name}` : parent;
        try {
          FS.unlink(path);
        } catch (error) {
          // Most bundle files will not exist yet.
        }
        return createDataFile(parent, name, ...args);
      };
      return bundle.default(bundleModule);
    });
  // Observe failures immediately, while preserving the rejection for card drawing.
  Module['shandalarAssetBundlePromise'].then(
    () => {
      Module['shandalarAssetBundleReady'] = true;
      console.log("Shandalar asset bundle loaded");
    },
    (error) => console.error("Failed to load Shandalar asset bundle:", error)
  );
});
#endif

extern int g_worker_should_exit;
extern int g_worker_exit_code;
extern int g_ui_ready;
extern int g_mouse_button_down;
extern HWND g_main_hwnd;

int shandalar_runtime_init(const char *asset_root);
void shandalar_runtime_shutdown(void);
void ShutdownGraphicsSystem(void);
extern int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE prevInstance, PSTR cmdLine, int nShowCmd);
extern int WINAPI FacemakerWinMain(HINSTANCE hInstance, HINSTANCE prevInstance, PSTR cmdLine, int nShowCmd);

static BOOL pump_shandalar_win32_ui(BOOL wait);
static BOOL pump_deckbuilder_ui(BOOL wait);
static BOOL pump_duel_ui(BOOL wait);

static SDL_Window *g_window;
static SDL_Renderer *g_renderer;
static SDL_Texture *g_texture;
static uint32_t *g_rgba;
static int g_texture_width;
static int g_texture_height;
static int g_facemaker_host_active;
static int g_deckbuilder_host_active;
static int g_duel_host_active;

/* The games take typed text at any time. Not on Android, where this opens the
 * on-screen keyboard: there text boxes ask for it (android_host.h). */
static void start_text_input(void)
{
#ifndef SHANDALAR_MOBILE
  SDL_StartTextInput(g_window);
#endif
}

static void stop_text_input(void)
{
  SDL_StopTextInput(g_window);
}

static void handle_window_close(const SDL_Event *event)
{
  if (event->type == SDL_EVENT_QUIT ||
      event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
  {
    /* Legacy adventure screens can stay in their own input loops indefinitely.
     * End the process here instead of leaving a quit flag for those loops. */
    exit(0);
  }
}

static int legacy_key(SDL_Keycode key)
{
  switch (key)
  {
  case SDLK_RETURN:
    return 0x1c0d;
  case SDLK_KP_ENTER:
    return 0x1c0d;
  case SDLK_ESCAPE:
    return 0x011b;
  case SDLK_BACKSPACE:
    return 0x0e08;
  case SDLK_DELETE:
    return 0x5300;
  case SDLK_INSERT:
    return 0x5200;
  case SDLK_HOME:
  case SDLK_KP_7:
    return 0x4700;
  case SDLK_END:
  case SDLK_KP_1:
    return 0x4f00;
  case SDLK_PAGEUP:
  case SDLK_KP_9:
    return 0x4900;
  case SDLK_PAGEDOWN:
  case SDLK_KP_3:
    return 0x5100;
  case SDLK_LEFT:
  case SDLK_KP_4:
    return 0x4b00;
  case SDLK_RIGHT:
  case SDLK_KP_6:
    return 0x4d00;
  case SDLK_UP:
  case SDLK_KP_8:
    return 0x4800;
  case SDLK_DOWN:
  case SDLK_KP_2:
    return 0x5000;
  default:
    return 0;
  }
}

static int shandalar_mouse_button_mask(Uint8 button)
{
  switch (button)
  {
  case SDL_BUTTON_LEFT:
    return 1;
  case SDL_BUTTON_RIGHT:
    return 2;
  default:
    return 0;
  }
}

/* A punctuation key's virtual-key code. Its character code would read as
 * another key: '.' as Delete, '-' as Insert, '\'' as Right. */
static UINT punctuation_virtual_key(SDL_Keycode key)
{
  switch (key)
  {
  case SDLK_SEMICOLON: return VK_OEM_1;
  case SDLK_EQUALS: return VK_OEM_PLUS;
  case SDLK_COMMA: return VK_OEM_COMMA;
  case SDLK_MINUS: return VK_OEM_MINUS;
  case SDLK_PERIOD: return VK_OEM_PERIOD;
  case SDLK_SLASH: return VK_OEM_2;
  case SDLK_GRAVE: return VK_OEM_3;
  case SDLK_LEFTBRACKET: return VK_OEM_4;
  case SDLK_BACKSLASH: return VK_OEM_5;
  case SDLK_RIGHTBRACKET: return VK_OEM_6;
  case SDLK_APOSTROPHE: return VK_OEM_7;
  default: return 0;
  }
}

static UINT facemaker_virtual_key(SDL_Keycode key)
{
  switch (key)
  {
  case SDLK_LEFT:
    return VK_LEFT;
  case SDLK_RIGHT:
    return VK_RIGHT;
  case SDLK_UP:
    return VK_UP;
  case SDLK_DOWN:
    return VK_DOWN;
  case SDLK_RETURN:
  case SDLK_KP_ENTER:
    return 0x0d;
  case SDLK_ESCAPE:
    return 0x1b;
  case SDLK_BACKSPACE:
    return 0x08;
  default:
    if (punctuation_virtual_key(key))
      return punctuation_virtual_key(key);
    return key >= 0 && key <= 0xff ? (UINT)key : 0;
  }
}

static UINT deckbuilder_virtual_key(SDL_Keycode key)
{
  switch (key)
  {
  case SDLK_LEFT:
    return VK_LEFT;
  case SDLK_RIGHT:
    return VK_RIGHT;
  case SDLK_UP:
    return VK_UP;
  case SDLK_DOWN:
    return VK_DOWN;
  case SDLK_HOME:
    return VK_HOME;
  case SDLK_END:
    return VK_END;
  case SDLK_PAGEUP:
    return VK_PRIOR;
  case SDLK_PAGEDOWN:
    return VK_NEXT;
  case SDLK_RETURN:
  case SDLK_KP_ENTER:
    return 0x0d;
  case SDLK_ESCAPE:
    return 0x1b;
  case SDLK_BACKSPACE:
    return 0x08;
  case SDLK_DELETE:
    return 0x2e;
  case SDLK_F1:
    return VK_F1;
  case SDLK_F2:
    return VK_F2;
  case SDLK_F3:
    return VK_F3;
  case SDLK_F4:
    return VK_F4;
  case SDLK_F5:
    return VK_F5;
  case SDLK_F6:
    return VK_F6;
  case SDLK_F8:
    return VK_F8;
  case SDLK_F9:
    return VK_F9;
  case SDLK_F10:
    return VK_F10;
  case SDLK_F12:
    return VK_F12;
  default:
    if (key >= 'a' && key <= 'z')
      return (UINT)(key - 'a' + 'A');
    if (punctuation_virtual_key(key))
      return punctuation_virtual_key(key);
    return key >= 0 && key <= 0xff ? (UINT)key : 0;
  }
}

static void forward_facemaker_keyboard_event(const SDL_Event *event)
{
  HWND focus = GetFocus();
  UINT key;
  if (!focus)
    return;
  if (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP)
  {
    key = facemaker_virtual_key(event->key.key);
    if (key)
      PostMessageA(focus, event->type == SDL_EVENT_KEY_DOWN ? WM_KEYDOWN : WM_KEYUP,
                   key, 0);
  }
  else if (event->type == SDL_EVENT_TEXT_INPUT && event->text.text)
  {
    const unsigned char *text = (const unsigned char *)event->text.text;
    while (*text)
      PostMessageA(focus, WM_CHAR, *text++, 0);
  }
}

/* Enter in a one-line edit, a list box or a closed combo box presses the
 * dialog's default button. */
static BOOL is_single_line_edit_return(HWND focus, const char *class_name, const SDL_Event *event)
{
  if (event->type != SDL_EVENT_KEY_DOWN ||
      (event->key.key != SDLK_RETURN && event->key.key != SDLK_KP_ENTER))
    return FALSE;
  if (SDL_strcasecmp(class_name, "LISTBOX") == 0)
    return TRUE;
  if (SDL_strcasecmp(class_name, "COMBOBOX") == 0)
    return !shandalar_win32_imgui_combo_list_open();
  return SDL_strcasecmp(class_name, "EDIT") == 0 &&
         (GetWindowLongA(focus, GWL_STYLE) & ES_MULTILINE) == 0;
}

static void forward_deckbuilder_keyboard_event(const SDL_Event *event)
{
  HWND focus = GetFocus();
  char class_name[32] = {0};
  UINT key;
  if (!focus)
    return;
  GetClassNameA(focus, class_name, sizeof(class_name));
  if ((SDL_strcasecmp(class_name, "EDIT") == 0 ||
       SDL_strcasecmp(class_name, "LISTBOX") == 0 ||
       SDL_strcasecmp(class_name, "COMBOBOX") == 0) &&
      (event->type != SDL_EVENT_KEY_DOWN || event->key.key != SDLK_ESCAPE) &&
      !is_single_line_edit_return(focus, class_name, event))
    return;
  if (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP)
  {
    key = deckbuilder_virtual_key(event->key.key);
    if (key)
      PostMessageA(focus, event->type == SDL_EVENT_KEY_DOWN ? WM_KEYDOWN : WM_KEYUP,
                   key, 0);
    /* Alt (Option) and an underlined letter, as in Magic.exe's main menu. */
    if (event->type == SDL_EVENT_KEY_DOWN && (event->key.mod & SDL_KMOD_ALT) &&
        !(event->key.mod & SDL_KMOD_CTRL) && event->key.key >= 'a' && event->key.key <= 'z')
      PostMessageA(focus, WM_SYSCHAR, (WPARAM)event->key.key, 0);
  }
  else if (event->type == SDL_EVENT_TEXT_INPUT && event->text.text)
  {
    const unsigned char *text = (const unsigned char *)event->text.text;
    while (*text)
      PostMessageA(focus, WM_CHAR, *text++, 0);
  }
}

#ifdef __EMSCRIPTEN__
EM_ASYNC_JS(void, wait_next_frame, (), {
  await new Promise(requestAnimationFrame);
});
#endif

/* Development aid, off unless set in the environment:
 *   SHANDALAR_DEBUG_CAPTURE_DIR=dir  save the frame as dir/frame_NNNN.bmp
 *                                    about once a second
 *                                    (SHANDALAR_DEBUG_CAPTURE_MS to change).
 *   SHANDALAR_DEBUG_INPUT="ms:x,y;ms:rx,y;ms:key=N;..."  at ms after the UI starts,
 *                                    left/right click at game pixel (x,y) or
 *                                    press SDL keycode N. */
static void debug_capture_frame(void)
{
  static const char *dir;
  static int checked;
  static Uint64 next_capture;
  static int frame_number;
  char path[1024];
  SDL_Surface *surface;
  Uint64 now;
  static Uint64 interval = 1000;
  if (!checked) {
    const char *ms = SDL_getenv("SHANDALAR_DEBUG_CAPTURE_MS");
    dir = SDL_getenv("SHANDALAR_DEBUG_CAPTURE_DIR");
    if (ms && SDL_atoi(ms) > 0)
      interval = (Uint64)SDL_atoi(ms);
    checked = 1;
  }
  if (!dir || !dir[0])
    return;
  now = SDL_GetTicks();
  if (now < next_capture)
    return;
  next_capture = now + interval;
  surface = SDL_RenderReadPixels(g_renderer, NULL);
  if (!surface) {
    SDL_Log("debug capture failed: %s", SDL_GetError());
    return;
  }
  SDL_snprintf(path, sizeof(path), "%s/frame_%04d.bmp", dir, frame_number++);
  SDL_SaveBMP(surface, path);
  SDL_DestroySurface(surface);
}

void shandalar_win32_imgui_set_debug_mouse(float logical_x, float logical_y);

static void debug_inject_input(void)
{
  static const char *script;
  static int checked;
  static Uint64 start;
  static SDL_Event pending_up;
  static int has_pending_up;
  static Uint64 release_at;
  Uint64 now;
  /* Hold a scripted click about as long as a real one before releasing it,
   * so code that polls the button state per frame sees it held. */
  if (has_pending_up) {
    if (SDL_GetTicks() < release_at)
      return;
    SDL_PushEvent(&pending_up);
    has_pending_up = 0;
    return;
  }
  if (!checked) {
    script = SDL_getenv("SHANDALAR_DEBUG_INPUT");
    start = SDL_GetTicks();
    checked = 1;
  }
  /* Times count from the first frame the UI pumps, not process start. */
  now = SDL_GetTicks() - start;
  while (script && *script) {
    char *end;
    long at = SDL_strtol(script, &end, 10);
    SDL_Event event;
    if (end == script || *end != ':') {
      script = NULL;
      break;
    }
    if ((Uint64)at > now)
      break;
    script = end + 1;
    SDL_zero(event);
    if (SDL_strncmp(script, "key=", 4) == 0) {
      SDL_Keycode key = (SDL_Keycode)SDL_strtol(script + 4, &end, 10);
      event.type = SDL_EVENT_KEY_DOWN;
      event.key.windowID = SDL_GetWindowID(g_window);
      event.key.key = key;
      event.key.scancode = SDL_GetScancodeFromKey(key, NULL);
      event.key.down = true;
      SDL_PushEvent(&event);
      event.type = SDL_EVENT_KEY_UP;
      event.key.down = false;
      SDL_PushEvent(&event);
    } else {
      Uint8 button = SDL_BUTTON_LEFT;
      if (*script == 'r') {
        button = SDL_BUTTON_RIGHT;
        ++script;
      }
      float x = (float)SDL_strtol(script, &end, 10);
      float y = (float)SDL_strtol(end + 1, &end, 10);
      shandalar_win32_imgui_set_debug_mouse(x, y);
      SDL_RenderCoordinatesToWindow(g_renderer, x, y, &x, &y);
      event.type = SDL_EVENT_MOUSE_MOTION;
      event.motion.windowID = SDL_GetWindowID(g_window);
      event.motion.x = x;
      event.motion.y = y;
      SDL_PushEvent(&event);
      SDL_zero(event);
      event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
      event.button.windowID = SDL_GetWindowID(g_window);
      event.button.button = button;
      event.button.down = true;
      event.button.clicks = 1;
      event.button.x = x;
      event.button.y = y;
      SDL_PushEvent(&event);
      pending_up = event;
      pending_up.type = SDL_EVENT_MOUSE_BUTTON_UP;
      pending_up.button.down = false;
      has_pending_up = 1;
      release_at = SDL_GetTicks() + 120;
      script = SDL_strchr(script, ';');
      if (script)
        ++script;
      return;
    }
    script = SDL_strchr(script, ';');
    if (script)
      ++script;
  }
}

static BOOL pump_facemaker_ui(BOOL wait)
{
  SDL_Event event;
#ifdef SHANDALAR_MOBILE
  shandalar_mobile_set_adventure_input(false);
#endif
  debug_inject_input();
  while (SDL_PollEvent(&event))
  {
    shandalar_win32_sdl_compositor_process_event(g_renderer, &event);
    handle_window_close(&event);
    forward_facemaker_keyboard_event(&event);
  }

  shandalar_window_content_changed(g_main_hwnd);
  SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
  SDL_RenderClear(g_renderer);
  shandalar_win32_sdl_compositor_present(g_renderer);
  debug_capture_frame();
  SDL_RenderPresent(g_renderer);

#ifdef __EMSCRIPTEN__
  if (wait)
    wait_next_frame();
  else
    emscripten_sleep(1);
#else
  if (wait)
    SDL_Delay(8);
#endif
  return g_facemaker_host_active;
}

static BOOL pump_deckbuilder_ui(BOOL wait)
{
  SDL_Event event;
#ifdef SHANDALAR_MOBILE
  shandalar_mobile_set_adventure_input(false);
#endif
  debug_inject_input();
  while (SDL_PollEvent(&event))
  {
    shandalar_win32_imgui_process_event(g_renderer, &event);
    handle_window_close(&event);
    forward_deckbuilder_keyboard_event(&event);
  }

  shandalar_win32_runtime_tick();
  shandalar_win32_mm_timers_tick();

  SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
  SDL_RenderClear(g_renderer);
  shandalar_win32_imgui_begin_frame();
  shandalar_win32_imgui_present(g_renderer);
  shandalar_deck_imgui_interaction_present();
  shandalar_win32_imgui_render(g_renderer);
  debug_capture_frame();
  SDL_RenderPresent(g_renderer);

#ifdef __EMSCRIPTEN__
  emscripten_sleep(wait ? 8 : 0);
#else
  if (wait)
    SDL_Delay(8);
#endif
  return g_deckbuilder_host_active;
}

static BOOL pump_duel_ui(BOOL wait)
{
  SDL_Event event;
#ifdef SHANDALAR_MOBILE
  shandalar_mobile_set_adventure_input(false);
#endif
  debug_inject_input();
  while (SDL_PollEvent(&event))
  {
    shandalar_win32_imgui_process_event(g_renderer, &event);
    shandalar_win32_sdl_compositor_process_event(g_renderer, &event);
    handle_window_close(&event);
    forward_deckbuilder_keyboard_event(&event);
  }

  shandalar_win32_runtime_tick();
  shandalar_win32_mm_timers_tick();
  shandalar_assets_update();
  SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
  SDL_RenderClear(g_renderer);
  shandalar_win32_imgui_begin_frame();
  shandalar_win32_imgui_present(g_renderer);
#ifdef SHANDALAR_MOBILE
  shandalar_deck_imgui_menu_button(); /* the deck builder's right-click menu */
#endif
  shandalar_win32_imgui_render(g_renderer);
  debug_capture_frame();
  SDL_RenderPresent(g_renderer);

#ifdef __EMSCRIPTEN__
  emscripten_sleep(wait ? 8 : 0);
#else
  if (wait)
    SDL_Delay(8);
#endif
  return g_duel_host_active;
}

static int ensure_framebuffer(int width, int height)
{
  if (width <= 0 || height <= 0)
    return 0;
  if (g_texture && g_texture_width == width && g_texture_height == height)
    return 1;
  SDL_DestroyTexture(g_texture);
  SDL_free(g_rgba);
  g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888,
                                SDL_TEXTUREACCESS_STREAMING, width, height);
  if (!g_texture)
  {
    g_rgba = NULL;
    g_texture_width = 0;
    g_texture_height = 0;
    return 0;
  }
  SDL_SetTextureScaleMode(g_texture, shandalar_win32_picture_scale_mode());
  g_rgba = (uint32_t *)SDL_malloc((size_t)width * (size_t)height * sizeof(uint32_t));
  if (!g_rgba)
  {
    SDL_DestroyTexture(g_texture);
    g_texture = NULL;
    g_texture_width = 0;
    g_texture_height = 0;
    return 0;
  }
  g_texture_width = width;
  g_texture_height = height;
  return 1;
}

static AdventureDialogDraw g_dialog_draw;
static void *g_dialog_state;

static void present_frame(void)
{
  if (!ensure_framebuffer(global_screen_width, global_screen_height) ||
      !shandalar_dc_copy_rgba(global_main_hdc, g_rgba,
                              global_screen_width * (int)sizeof(uint32_t)))
    return;

  SDL_UpdateTexture(g_texture, NULL, g_rgba,
                    global_screen_width * (int)sizeof(uint32_t));
  SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
  SDL_RenderClear(g_renderer);
  SDL_RenderTexture(g_renderer, g_texture, NULL, NULL);
  if (g_dialog_draw)
  {
    shandalar_win32_imgui_begin_logical_frame(global_screen_width, global_screen_height);
    int keep_open = g_dialog_draw(g_dialog_state);
    shandalar_win32_imgui_render(g_renderer);
    if (!keep_open)
      g_dialog_draw = NULL;
  }
  debug_capture_frame();
  SDL_RenderPresent(g_renderer);
}

int shandalar_host_run_facemaker(const char *asset_root, const char *writable_root)
{
  HDC shandalar_hdc = global_main_hdc;
  int shandalar_width = global_screen_width;
  int shandalar_height = global_screen_height;
  char module_path[1024];
  char cmd_line[16] = "/S";
  int result;

  (void)writable_root;
  SDL_SetWindowTitle(g_window, "Magic: Facemaker");
  SDL_SetRenderLogicalPresentation(g_renderer, 1024, 768,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);
  start_text_input();
  if (!shandalar_win32_sdl_compositor_init(g_renderer))
    return 0;

  shandalar_assets_set_root(asset_root);

  SDL_snprintf(module_path, sizeof(module_path), "%s/Facemaker.exe", asset_root);
  shandalar_win32_set_module_path(module_path);
  shandalar_set_default_font_root(asset_root);
  shandalar_win32_set_pump_proc(pump_facemaker_ui);
  shandalar_win32_clear_quit_message();
  g_worker_should_exit = 0;
  g_worker_exit_code = 0;
  g_ui_ready = 0;
  g_mouse_button_down = 0;
  g_facemaker_host_active = 1;

  if (g_graphics_pages[0] || g_graphics_pages[1])
    ShutdownGraphicsSystem();

  result = FacemakerWinMain((HINSTANCE)1, (HINSTANCE)0, cmd_line, SW_SHOW);

  g_facemaker_host_active = 0;
  shandalar_win32_set_pump_proc(NULL);
  shandalar_win32_sdl_compositor_shutdown();
  ShutdownGraphicsSystem();
  global_main_hdc = shandalar_hdc;
  global_screen_width = shandalar_width;
  global_screen_height = shandalar_height;
  stop_text_input();
  start_text_input();
  SDL_SetWindowTitle(g_window, "Magic: Shandalar");
  SDL_SetRenderLogicalPresentation(g_renderer, global_screen_width, global_screen_height,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);
  return result == 0;
}

void shandalar_host_begin_deckbuilder(void)
{
  SDL_SetWindowTitle(g_window, "Magic: Deck Builder");
  SDL_SetRenderLogicalPresentation(g_renderer, 1024, 768,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);
  start_text_input();
  if (!shandalar_win32_imgui_init(g_window, g_renderer))
  {
    printf("shandalar: deckbuilder imgui init failed\n");
    return;
  }
  shandalar_win32_clear_quit_message();
  g_deckbuilder_host_active = 1;
  shandalar_win32_set_pump_proc(pump_deckbuilder_ui);
}

void shandalar_host_end_deckbuilder(void)
{
  g_deckbuilder_host_active = 0;
  shandalar_win32_set_pump_proc(pump_shandalar_win32_ui);
  shandalar_win32_clear_quit_message();
  shandalar_deck_imgui_interaction_shutdown();
  shandalar_win32_imgui_shutdown();
  stop_text_input();
  start_text_input();
  SDL_SetWindowTitle(g_window, "Magic: Shandalar");
  SDL_SetRenderLogicalPresentation(g_renderer, global_screen_width, global_screen_height,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

void shandalar_host_begin_duel(void)
{
  SDL_SetWindowTitle(g_window, "Magic: The Gathering");
  /* The duel's windows are laid out on the virtual screen (1024x768 unless
   * the host chose another size). */
  SDL_SetRenderLogicalPresentation(g_renderer, GetSystemMetrics(SM_CXSCREEN),
                                   GetSystemMetrics(SM_CYSCREEN),
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);
  start_text_input();
  if (!shandalar_win32_imgui_init(g_window, g_renderer))
  {
    printf("shandalar: duel imgui init failed\n");
    return;
  }
  shandalar_win32_clear_quit_message();
  g_duel_host_active = 1;
  shandalar_win32_set_pump_proc(pump_duel_ui);
}

void shandalar_host_end_duel(void)
{
  g_duel_host_active = 0;
  shandalar_win32_set_pump_proc(pump_shandalar_win32_ui);
  shandalar_win32_clear_quit_message();
  shandalar_win32_imgui_shutdown();
  stop_text_input();
  start_text_input();
  SDL_SetWindowTitle(g_window, "Magic: Shandalar");
  SDL_SetRenderLogicalPresentation(g_renderer, global_screen_width, global_screen_height,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

/* Typed text waiting for the game. Its own key "queue" returns the newest key
 * first, which jumbles letters that arrive together, so it gets one at a time. */
static int g_typed_keys[64];
static int g_typed_count;
static Uint64 g_typed_at;

static void add_typed_key(int key)
{
  if (g_typed_count < (int)SDL_arraysize(g_typed_keys))
    g_typed_keys[g_typed_count++] = key;
  g_typed_at = SDL_GetTicks();
}

static void hand_over_typed_key(void)
{
  if (g_typed_count == 0)
    return;
  if (SDL_GetTicks() - g_typed_at > 2000) {
    g_typed_count = 0; /* this screen takes no text */
    return;
  }
  if (g_key_input_queue_count > 0)
    return;
  PushQueuedKeyInput(g_typed_keys[0]);
  SDL_memmove(&g_typed_keys[0], &g_typed_keys[1], (size_t)--g_typed_count * sizeof(g_typed_keys[0]));
}

void shandalar_host_pump(void)
{
  SDL_Event event;
#ifdef SHANDALAR_MOBILE
  shandalar_mobile_set_adventure_input(true);
#endif
  debug_inject_input();
  float x;
  float y;
  // Held arrow state (arrows + numpad 2/4/6/8) for diagonal chording.
  // Adventure movement already handles 8 directions via 0x4700/0x4900/0x4f00/0x5100,
  // but plain arrows can only express 4. When two orthogonal arrows are held,
  // synthesize the diagonal keycode instead.
  static int s_up_held = 0;
  static int s_down_held = 0;
  static int s_left_held = 0;
  static int s_right_held = 0;
  static int dialog_buttons;
  static bool dialog_keys[SDL_SCANCODE_COUNT];
  if (g_dialog_draw)
    s_up_held = s_down_held = s_left_held = s_right_held = 0;
  while (SDL_PollEvent(&event))
  {
    handle_window_close(&event);
    // A dialog can close before the matching release or key repeat arrives.
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP)
    {
      int mask = shandalar_mouse_button_mask(event.button.button);
      if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && (dialog_buttons & mask))
      {
        dialog_buttons &= ~mask;
        if (!g_dialog_draw)
          continue;
      }
      else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
      {
        dialog_buttons &= ~mask;
        if (g_dialog_draw)
          dialog_buttons |= mask;
      }
    }
    if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP)
    {
      SDL_Scancode code = event.key.scancode;
      if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
        dialog_keys[code] = g_dialog_draw != NULL;
      if (!g_dialog_draw && dialog_keys[code])
      {
        if (event.type == SDL_EVENT_KEY_UP)
          dialog_keys[code] = false;
        continue;
      }
    }
    if (g_dialog_draw)
    {
      shandalar_win32_imgui_process_event(g_renderer, &event);
      if (event.type != SDL_EVENT_MOUSE_MOTION)
        continue;
    }
    switch (event.type)
    {
    case SDL_EVENT_MOUSE_MOTION:
      x = event.motion.x;
      y = event.motion.y;
      SDL_RenderCoordinatesFromWindow(g_renderer, x, y, &x, &y);
      g_mouse_x = (int)x;
      g_mouse_y = (int)y;
      break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
      x = event.button.x;
      y = event.button.y;
      SDL_RenderCoordinatesFromWindow(g_renderer, x, y, &x, &y);
      g_mouse_x = (int)x;
      g_mouse_y = (int)y;
      g_mouse_button_down_mask |= shandalar_mouse_button_mask(event.button.button);
      break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
      x = event.button.x;
      y = event.button.y;
      SDL_RenderCoordinatesFromWindow(g_renderer, x, y, &x, &y);
      g_mouse_x = (int)x;
      g_mouse_y = (int)y;
      g_mouse_button_released_mask |= shandalar_mouse_button_mask(event.button.button);
      g_mouse_button_down_mask &= ~shandalar_mouse_button_mask(event.button.button);
      break;
    case SDL_EVENT_KEY_DOWN:
    {
      int key = 0;
      int diagonal = 0;
      switch (event.key.key)
      {
      case SDLK_UP:
      case SDLK_KP_8:
        s_up_held = 1;
        break;
      case SDLK_DOWN:
      case SDLK_KP_2:
        s_down_held = 1;
        break;
      case SDLK_LEFT:
      case SDLK_KP_4:
        s_left_held = 1;
        break;
      case SDLK_RIGHT:
      case SDLK_KP_6:
        s_right_held = 1;
        break;
      default:
        break;
      }
      if (s_up_held && s_left_held)
        diagonal = 0x4700;
      else if (s_up_held && s_right_held)
        diagonal = 0x4900;
      else if (s_down_held && s_left_held)
        diagonal = 0x4f00;
      else if (s_down_held && s_right_held)
        diagonal = 0x5100;
      if (diagonal)
      {
        PushQueuedKeyInput(diagonal);
        break;
      }
      if (event.key.key == SDLK_TAB)
        key = (event.key.mod & SDL_KMOD_SHIFT) ? 0x0f0f : 0x0f09;
      else
        key = legacy_key(event.key.key);
      if (key && g_typed_count > 0)
        add_typed_key(key); /* after the text before it */
      else if (key)
        PushQueuedKeyInput(key);
      break;
    }
    case SDL_EVENT_KEY_UP:
    {
      int diagonal = 0;
      switch (event.key.key)
      {
      case SDLK_UP:
      case SDLK_KP_8:
        s_up_held = 0;
        break;
      case SDLK_DOWN:
      case SDLK_KP_2:
        s_down_held = 0;
        break;
      case SDLK_LEFT:
      case SDLK_KP_4:
        s_left_held = 0;
        break;
      case SDLK_RIGHT:
      case SDLK_KP_6:
        s_right_held = 0;
        break;
      default:
        break;
      }
      if (s_up_held && s_left_held)
        diagonal = 0x4700;
      else if (s_up_held && s_right_held)
        diagonal = 0x4900;
      else if (s_down_held && s_left_held)
        diagonal = 0x4f00;
      else if (s_down_held && s_right_held)
        diagonal = 0x5100;
      if (diagonal)
      {
        PushQueuedKeyInput(diagonal);
      }
      else if (s_up_held)
      {
        PushQueuedKeyInput(0x4800);
      }
      else if (s_down_held)
      {
        PushQueuedKeyInput(0x5000);
      }
      else if (s_left_held)
      {
        PushQueuedKeyInput(0x4b00);
      }
      else if (s_right_held)
      {
        PushQueuedKeyInput(0x4d00);
      }
      break;
    }
    case SDL_EVENT_TEXT_INPUT:
    {
      /* Touch keyboards and input methods send several characters at once. */
      const char *text = event.text.text;
      Uint32 character;
      while (text && (character = SDL_StepUTF8(&text, NULL)) != 0)
        if (character < 0x100)
          add_typed_key((int)character);
    }
      break;
    }
  }
  hand_over_typed_key();
  shandalar_win32_runtime_tick();
  shandalar_win32_mm_timers_tick();
  shandalar_assets_update();
  present_frame();
#ifdef __EMSCRIPTEN__
  wait_next_frame();
#else
  SDL_Delay(1);
#endif
}

void adventure_run_dialog(AdventureDialogDraw draw, void *state)
{
  if (g_dialog_draw || !draw)
    return;
  ClearInputAndWaitForMouseRelease();
  if (!shandalar_win32_imgui_init(g_window, g_renderer))
  {
    SDL_Log("Adventure dialog initialization failed: %s", SDL_GetError());
    return;
  }
  g_dialog_state = state;
  g_dialog_draw = draw;
  while (g_dialog_draw)
    shandalar_host_pump();
  g_dialog_draw = NULL;
  g_dialog_state = NULL;
  shandalar_win32_imgui_shutdown();
  start_text_input();
  g_mouse_button_down_mask = g_mouse_button_released_mask = g_mouse_button_mask_snapshot = 0;
  ClearQueuedKeyInput();
}

static BOOL pump_shandalar_win32_ui(BOOL wait)
{
  (void)wait;
  shandalar_host_pump();
  return TRUE;
}

SDL_Window *shandalar_host_sdl_window(void)
{
  return g_window;
}

/* Window controls drawn by the game itself (Magic.exe's shell): the game
 * screen keeps its size and is scaled to the SDL window. */
void shandalar_host_toggle_fullscreen(void)
{
  if (g_window)
    SDL_SetWindowFullscreen(g_window,
                            (SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN) == 0);
}

void shandalar_host_minimize(void)
{
  if (g_window)
    SDL_MinimizeWindow(g_window);
}

SDL_Renderer *shandalar_host_sdl_renderer(void)
{
  return g_renderer;
}

#ifdef SHANDALAR_STANDALONE_DUEL
int magic_shell_port_main(HINSTANCE instance, int show, int argc, char **argv);
void magic_shell_port_leave(void);
#endif

#ifdef SDL_PLATFORM_IOS
#include "ios_host.h"
static int game_main(int argc, char **argv);

int main(int argc, char **argv)
{
  return shandalar_ios_main(argc, argv, game_main);
}

static int game_main(int argc, char **argv)
#else
int main(int argc, char **argv)
#endif
{
  char cmd_line[1] = "";
  const char *asset_root;
  const char *icon_path = SDL_getenv("SHANDALAR_WINDOW_ICON");
  int result;
#ifdef SHANDALAR_MOBILE
  shandalar_report_install();
#endif
  if (!shandalar_mod_init_from_args(&argc, argv)) {
    SDL_Log("shandalar: mod setup failed: %s", SDL_GetError());
    return 1;
  }
  asset_root = argc > 1 ? argv[1] : SHANDALAR_NATIVE_ASSET_ROOT;
#ifdef __EMSCRIPTEN__
  asset_root = argc > 1 ? argv[1] : "/assets";
#endif
#ifdef SHANDALAR_STANDALONE_DUEL
  /* Magic.exe options like /start may come first; then use the default root. */
  if (argc > 1 && argv[1][0] == '/' && SDL_strlen(argv[1]) < 8)
    asset_root = SHANDALAR_NATIVE_ASSET_ROOT;
#endif
  SDL_SetHint(SDL_HINT_APP_ID, "shandalar");
#ifdef SHANDALAR_MOBILE
  /* android_host.c makes the mouse input, and Back is Escape. */
  SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
  SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
#endif
  if (!SDL_Init(SDL_INIT_VIDEO))
    return 1;
  if (!shandalar_runtime_init(asset_root))
    return 1;
#ifdef __EMSCRIPTEN__
  load_shandalar_asset_bundle();
#endif
  global_screen_width = 0x400;
  global_screen_height = 0x300;
#ifdef SHANDALAR_STANDALONE_DUEL
  if (!SDL_CreateWindowAndRenderer("Magic: The Gathering", global_screen_width,
#else
  if (!SDL_CreateWindowAndRenderer("Magic: Shandalar", global_screen_width,
#endif
                                   global_screen_height, GAME_WINDOW_FLAGS,
                                   &g_window, &g_renderer))
    return 1;
#ifdef SHANDALAR_MOBILE
  shandalar_mobile_window_ready(g_window);
#endif
  if (icon_path && icon_path[0]) {
    SDL_Surface *icon = IMG_Load(icon_path);
    if (icon) {
      SDL_SetWindowIcon(g_window, icon);
      SDL_DestroySurface(icon);
    }
  }
  SDL_SetRenderLogicalPresentation(g_renderer, global_screen_width, global_screen_height,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);
  if (!ensure_framebuffer(global_screen_width, global_screen_height))
    return 1;
  statwin_set_renderer(g_renderer);
  start_text_input();
  shandalar_win32_set_pump_proc(pump_shandalar_win32_ui);
#ifdef SHANDALAR_STANDALONE_DUEL
  (void)cmd_line;
  result = magic_shell_port_main((HINSTANCE)1, SW_SHOW, argc, argv);
#ifdef SDL_PLATFORM_IOS
  /* World: there is no other program to start here, so the adventure follows
   * the shell in this one, on the screen it would have opened itself. */
  if (shandalar_ios_adventure_wanted()) {
    magic_shell_port_leave();
    global_screen_width = 0x400;
    global_screen_height = 0x300;
    SDL_SetRenderLogicalPresentation(g_renderer, global_screen_width, global_screen_height,
                                     SDL_LOGICAL_PRESENTATION_LETTERBOX);
    if (!ensure_framebuffer(global_screen_width, global_screen_height))
      return 1;
    SDL_SetWindowTitle(g_window, "Magic: Shandalar");
    shandalar_win32_set_pump_proc(pump_shandalar_win32_ui);
    shandalar_adventure_display_start();
    result = WinMain((HINSTANCE)1, (HINSTANCE)0, cmd_line, SW_SHOW);
  }
#endif
#else
  if (!FileExists("decks\\0179.dck"))
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Shandalar", SHANDALAR_DECKS_MISSING, g_window);
  shandalar_adventure_display_start();
  result = WinMain((HINSTANCE)1, (HINSTANCE)0, cmd_line, SW_SHOW);
#endif
  shandalar_win32_set_pump_proc(NULL);
  ShutdownGraphicsSystem();
  shandalar_win32_reset();
  shandalar_win32_mm_timers_reset();
  global_main_hdc = NULL;
  SDL_free(g_rgba);
  SDL_DestroyTexture(g_texture);
  statwin_set_renderer(NULL);
  SDL_DestroyRenderer(g_renderer);
  SDL_DestroyWindow(g_window);
  shandalar_runtime_shutdown();
  shandalar_mod_unload();
  SDL_Quit();
  return result;
}
