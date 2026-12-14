/* Android parts of the SDL host; the Java side is in src/android. */
#ifdef __ANDROID__
#include "android_host.h"
#include "android_report.h"

#include <jni.h>

#include "platform/winuser_sdl_compositor.h"

void shandalar_win32_imgui_set_debug_mouse(float logical_x, float logical_y);
SDL_Window *shandalar_host_sdl_window(void);
SDL_Renderer *shandalar_host_sdl_renderer(void);

/* ---- Touch ---------------------------------------------------------------- */

#define HOLD_MS 450      /* still this long: right click */
#define WALK_HOLD_MS 180 /* the same in the adventure: keep the button down */
#define CLICK_MS 80      /* a click's length; some code polls the button */
#define DOUBLE_TAP_MS 400
#define QUEUE_SIZE 32

typedef enum TouchPhase {
  TOUCH_NONE,
  TOUCH_PENDING, /* down, not yet known to be a tap, a hold or a drag */
  TOUCH_DRAG,
  TOUCH_SCROLL,
  TOUCH_HOVER,   /* look at what is below the finger */
  TOUCH_DONE     /* the hold's right click was sent; wait for the release */
} TouchPhase;

static struct {
  TouchPhase phase;
  SDL_FingerID finger;
  Uint64 down_at;
  float x, y;         /* where the finger went down */
  float tap_x, tap_y; /* what a tap there is meant for */
  Uint64 last_tap_at;
  float last_tap_x, last_tap_y;
  bool adventure;
} g_touch;

/* Scrolling, in the virtual screen's pixels, goes on when the finger lifts. */
static struct {
  bool gliding;
  float x, y; /* last position */
  float speed_x, speed_y; /* per second */
  Uint64 at; /* ns */
} g_scroll;

static struct {
  SDL_Event event;
  Uint64 due;
} g_queue[QUEUE_SIZE];
static int g_queue_count;

static void window_to_screen(float *x, float *y)
{
  SDL_RenderCoordinatesFromWindow(shandalar_host_sdl_renderer(), *x, *y, x, y);
}

void shandalar_android_set_adventure_input(bool adventure)
{
  g_touch.adventure = adventure;
}

static void move_pointer(float x, float y)
{
  float logical_x;
  float logical_y;
  if (SDL_RenderCoordinatesFromWindow(shandalar_host_sdl_renderer(), x, y, &logical_x,
                                      &logical_y))
    shandalar_win32_imgui_set_debug_mouse(logical_x, logical_y);
}

/* Queued events keep their order; a delay also holds back those after it. */
static void queue_event(const SDL_Event *event, Uint64 delay)
{
  Uint64 due = SDL_GetTicks() + delay;
  if (g_queue_count == QUEUE_SIZE)
    return;
  if (g_queue_count > 0 && g_queue[g_queue_count - 1].due + delay > due)
    due = g_queue[g_queue_count - 1].due + delay;
  g_queue[g_queue_count].event = *event;
  g_queue[g_queue_count++].due = due;
}

static void queue_motion(float x, float y, SDL_MouseButtonFlags buttons)
{
  SDL_Event event;
  SDL_zero(event);
  event.type = SDL_EVENT_MOUSE_MOTION;
  event.motion.timestamp = SDL_GetTicksNS();
  event.motion.windowID = SDL_GetWindowID(shandalar_host_sdl_window());
  event.motion.state = buttons;
  event.motion.x = x;
  event.motion.y = y;
  queue_event(&event, 0);
}

static void queue_button(Uint8 button, bool down, float x, float y, Uint8 clicks, Uint64 delay)
{
  SDL_Event event;
  SDL_zero(event);
  event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
  event.button.timestamp = SDL_GetTicksNS();
  event.button.windowID = SDL_GetWindowID(shandalar_host_sdl_window());
  event.button.button = button;
  event.button.down = down;
  event.button.clicks = clicks;
  event.button.x = x;
  event.button.y = y;
  queue_event(&event, delay);
}

/* Tells what the finger that went down at g_touch.x, g_touch.y and is now at
 * x, y does, and starts it. */
static void begin_drag(float x, float y, Uint64 at)
{
  TouchDragKind kind = TOUCH_DRAG_BUTTON;
  if (!g_touch.adventure) {
    float from_x = g_touch.x;
    float from_y = g_touch.y;
    float to_x = x;
    float to_y = y;
    window_to_screen(&from_x, &from_y);
    window_to_screen(&to_x, &to_y);
    kind = shandalar_win32_touch_drag_kind(from_x, from_y, to_x - from_x, to_y - from_y);
    g_scroll.x = from_x;
    g_scroll.y = from_y;
    g_scroll.speed_x = g_scroll.speed_y = 0.0f;
    g_scroll.at = at;
  }
  if (kind == TOUCH_DRAG_SCROLL) {
    g_touch.phase = TOUCH_SCROLL;
  } else if (kind == TOUCH_DRAG_HOVER) {
    g_touch.phase = TOUCH_HOVER;
  } else {
    g_touch.phase = TOUCH_DRAG;
    queue_button(SDL_BUTTON_LEFT, true, g_touch.x, g_touch.y, 1, 0);
  }
}

static void scroll_to(float x, float y, Uint64 at)
{
  const float seconds = at > g_scroll.at ? (float)(at - g_scroll.at) / 1e9f : 0.0f;
  window_to_screen(&x, &y);
  if (seconds > 0.0005f) {
    g_scroll.speed_x += ((x - g_scroll.x) / seconds - g_scroll.speed_x) * 0.4f;
    g_scroll.speed_y += ((y - g_scroll.y) / seconds - g_scroll.speed_y) * 0.4f;
    g_scroll.at = at;
  }
  shandalar_win32_touch_scroll_by(x - g_scroll.x, y - g_scroll.y);
  g_scroll.x = x;
  g_scroll.y = y;
}

static void glide(void)
{
  const Uint64 now = SDL_GetTicksNS();
  const float seconds = now > g_scroll.at ? (float)(now - g_scroll.at) / 1e9f : 0.0f;
  if (!g_scroll.gliding || seconds < 0.008f)
    return;
  g_scroll.at = now;
  if (SDL_fabsf(g_scroll.speed_x) + SDL_fabsf(g_scroll.speed_y) < 40.0f ||
      !shandalar_win32_touch_scroll_by(g_scroll.speed_x * seconds, g_scroll.speed_y * seconds))
    g_scroll.gliding = false;
  g_scroll.speed_x *= SDL_expf(-2.0f * seconds);
  g_scroll.speed_y *= SDL_expf(-2.0f * seconds);
}

static void handle_finger(const SDL_TouchFingerEvent *finger)
{
  const Uint64 now = SDL_GetTicks();
  int width = 0;
  int height = 0;
  float x;
  float y;
  float slop;
  SDL_GetWindowSize(shandalar_host_sdl_window(), &width, &height);
  x = finger->x * (float)width;
  y = finger->y * (float)height;
  slop = (float)SDL_min(width, height) * 0.02f;

  if (finger->type == SDL_EVENT_FINGER_DOWN) {
    if (g_touch.phase != TOUCH_NONE)
      return; /* one finger at a time */
    g_touch.phase = TOUCH_PENDING;
    g_touch.finger = finger->fingerID;
    g_touch.down_at = now;
    g_scroll.gliding = false;
    g_touch.x = g_touch.tap_x = x;
    g_touch.y = g_touch.tap_y = y;
    if (!g_touch.adventure) {
      float from_x = x;
      float from_y = y;
      float to_x;
      float to_y;
      window_to_screen(&from_x, &from_y);
      to_x = from_x;
      to_y = from_y;
      shandalar_win32_touch_snap(&to_x, &to_y);
      if (to_x != from_x || to_y != from_y)
        SDL_RenderCoordinatesToWindow(shandalar_host_sdl_renderer(), to_x, to_y, &g_touch.tap_x,
                                      &g_touch.tap_y);
    }
    queue_motion(g_touch.tap_x, g_touch.tap_y, 0); /* hover: shows the card under the finger */
    return;
  }
  if (g_touch.phase == TOUCH_NONE || finger->fingerID != g_touch.finger)
    return;
  if (finger->type == SDL_EVENT_FINGER_MOTION) {
    if (g_touch.phase == TOUCH_PENDING &&
        (SDL_fabsf(x - g_touch.x) > slop || SDL_fabsf(y - g_touch.y) > slop))
      begin_drag(x, y, finger->timestamp);
    if (g_touch.phase == TOUCH_DRAG)
      queue_motion(x, y, SDL_BUTTON_LMASK);
    else if (g_touch.phase == TOUCH_HOVER)
      queue_motion(x, y, 0);
    else if (g_touch.phase == TOUCH_SCROLL)
      scroll_to(x, y, finger->timestamp);
    return;
  }
  /* Up or cancelled. */
  if (g_touch.phase == TOUCH_PENDING && finger->type == SDL_EVENT_FINGER_UP) {
    const bool again = now - g_touch.last_tap_at < DOUBLE_TAP_MS &&
                       SDL_fabsf(g_touch.x - g_touch.last_tap_x) < slop * 2.0f &&
                       SDL_fabsf(g_touch.y - g_touch.last_tap_y) < slop * 2.0f;
    const Uint8 clicks = again ? 2 : 1;
    queue_button(SDL_BUTTON_LEFT, true, g_touch.tap_x, g_touch.tap_y, clicks, 0);
    queue_button(SDL_BUTTON_LEFT, false, g_touch.tap_x, g_touch.tap_y, clicks, CLICK_MS);
    g_touch.last_tap_at = again ? 0 : now;
    g_touch.last_tap_x = g_touch.x;
    g_touch.last_tap_y = g_touch.y;
  } else if (g_touch.phase == TOUCH_DRAG) {
    queue_button(SDL_BUTTON_LEFT, false, x, y, 1, 0);
  } else if (g_touch.phase == TOUCH_SCROLL) {
    /* Not if the finger stopped first. */
    g_scroll.gliding = finger->type == SDL_EVENT_FINGER_UP &&
                       finger->timestamp < g_scroll.at + SDL_MS_TO_NS(60);
  }
  g_touch.phase = TOUCH_NONE;
}

static bool take_due_event(SDL_Event *event)
{
  if (g_queue_count == 0 || SDL_GetTicks() < g_queue[0].due)
    return false;
  *event = g_queue[0].event;
  SDL_memmove(&g_queue[0], &g_queue[1], (size_t)--g_queue_count * sizeof(g_queue[0]));
  if (event->type == SDL_EVENT_MOUSE_MOTION)
    move_pointer(event->motion.x, event->motion.y);
  else
    move_pointer(event->button.x, event->button.y);
  return true;
}

bool shandalar_android_poll_event(SDL_Event *event)
{
  shandalar_report_heartbeat();
  glide();
  if (g_touch.adventure && g_touch.phase == TOUCH_PENDING &&
      SDL_GetTicks() - g_touch.down_at >= WALK_HOLD_MS) {
    begin_drag(g_touch.x, g_touch.y, SDL_GetTicksNS());
  } else if (g_touch.phase == TOUCH_PENDING && SDL_GetTicks() - g_touch.down_at >= HOLD_MS) {
    g_touch.phase = TOUCH_DONE;
    queue_button(SDL_BUTTON_RIGHT, true, g_touch.x, g_touch.y, 1, 0);
    queue_button(SDL_BUTTON_RIGHT, false, g_touch.x, g_touch.y, 1, CLICK_MS);
  }
  for (;;) {
    if (take_due_event(event))
      return true;
    if (!SDL_PollEvent(event))
      return false;
    switch (event->type) {
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
      handle_finger(&event->tfinger);
      continue;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
      if (event->key.key == SDLK_AC_BACK) {
        event->key.key = SDLK_ESCAPE;
        event->key.scancode = SDL_SCANCODE_ESCAPE;
      }
      return true;
    case SDL_EVENT_MOUSE_MOTION: /* a real mouse */
      move_pointer(event->motion.x, event->motion.y);
      return true;
    default:
      return true;
    }
  }
}

void shandalar_android_show_keyboard(int x, int y, int width, int height)
{
  SDL_Renderer *renderer = shandalar_host_sdl_renderer();
  float left, top, right, bottom;
  if (SDL_RenderCoordinatesToWindow(renderer, (float)x, (float)y, &left, &top) &&
      SDL_RenderCoordinatesToWindow(renderer, (float)(x + width), (float)(y + height), &right,
                                    &bottom)) {
    const SDL_Rect area = {(int)left, (int)top, (int)(right - left), (int)(bottom - top)};
    SDL_SetTextInputArea(shandalar_host_sdl_window(), &area, 0);
  }
  SDL_StartTextInput(shandalar_host_sdl_window());
}

void shandalar_android_hide_keyboard(void)
{
  SDL_StopTextInput(shandalar_host_sdl_window());
}

/* ---- Calls into GameActivity ---------------------------------------------- */

static bool clear_exception(JNIEnv *env)
{
  if (!(*env)->ExceptionCheck(env))
    return false;
  (*env)->ExceptionDescribe(env);
  (*env)->ExceptionClear(env);
  return true;
}

bool shandalar_android_file_dialog(bool save, const char *folder, const char *extension,
                                   char *path, size_t path_size)
{
  JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
  jobject activity = (jobject)SDL_GetAndroidActivity();
  bool chosen = false;
  jclass type;
  jmethodID method;
  if (!env || !activity || (*env)->PushLocalFrame(env, 8) != 0)
    return false;
  type = (*env)->GetObjectClass(env, activity);
  method = (*env)->GetMethodID(env, type, "chooseSave",
                               "(ZLjava/lang/String;Ljava/lang/String;)Ljava/lang/String;");
  if (method) {
    jstring result = (jstring)(*env)->CallObjectMethod(
        env, activity, method, (jboolean)save, (*env)->NewStringUTF(env, folder),
        (*env)->NewStringUTF(env, extension));
    if (!clear_exception(env) && result) {
      const char *text = (*env)->GetStringUTFChars(env, result, NULL);
      if (text) {
        chosen = SDL_strlcpy(path, text, path_size) < path_size;
        (*env)->ReleaseStringUTFChars(env, result, text);
      }
    }
  }
  clear_exception(env);
  (*env)->PopLocalFrame(env, NULL);
  (*env)->DeleteLocalRef(env, activity);
  return chosen;
}

int shandalar_android_choose_item(const char *items, int current)
{
  JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
  jobject activity = (jobject)SDL_GetAndroidActivity();
  const jsize length = (jsize)SDL_strlen(items);
  int chosen = -1;
  jclass type;
  jmethodID method;
  jbyteArray text;
  if (!env || !activity || (*env)->PushLocalFrame(env, 8) != 0)
    return -1;
  type = (*env)->GetObjectClass(env, activity);
  method = (*env)->GetMethodID(env, type, "chooseItem", "([BI)I");
  text = method ? (*env)->NewByteArray(env, length) : NULL;
  if (text) {
    (*env)->SetByteArrayRegion(env, text, 0, length, (const jbyte *)items);
    chosen = (*env)->CallIntMethod(env, activity, method, text, (jint)current);
    if (clear_exception(env))
      chosen = -1;
  }
  clear_exception(env);
  (*env)->PopLocalFrame(env, NULL);
  (*env)->DeleteLocalRef(env, activity);
  return chosen;
}

bool shandalar_android_start_adventure(void)
{
  JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
  jobject activity = (jobject)SDL_GetAndroidActivity();
  bool started = false;
  jclass type;
  jmethodID method;
  if (!env || !activity || (*env)->PushLocalFrame(env, 4) != 0)
    return false;
  type = (*env)->GetObjectClass(env, activity);
  method = (*env)->GetMethodID(env, type, "startAdventure", "()V");
  if (method) {
    (*env)->CallVoidMethod(env, activity, method);
    started = !(*env)->ExceptionCheck(env);
  }
  clear_exception(env);
  (*env)->PopLocalFrame(env, NULL);
  (*env)->DeleteLocalRef(env, activity);
  return started;
}
#else
typedef int shandalar_android_host_unused;
#endif
