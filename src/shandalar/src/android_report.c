#ifdef __ANDROID__
#include "android_report.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <jni.h>
#include <link.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

#include <SDL3/SDL.h>

#include "defs.h"
#include "magic/src/game_support.h"
#include "magic/src/global_state.h"

/* The signal handlers below may interrupt anything, also malloc() or printf().
 * They use only write(), what was prepared before, and the stack itself. */

#define CAPTURE_SIGNAL SIGUSR2
#define MAX_FRAMES 64
#define MAX_MODULES 400
#define NOTE_COUNT 8
#define NOTE_SIZE 300
#define STATE_SIZE 6000

static const int CRASH_SIGNALS[] = {SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE, SIGTRAP};
static struct sigaction g_previous[SDL_arraysize(CRASH_SIGNALS)];

typedef struct Module {
  uintptr_t start;
  uintptr_t end;
  uintptr_t base;
  const char *name; /* the linker keeps these */
} Module;
static Module g_modules[MAX_MODULES];
static int g_module_count;

static char g_crash_path[512];
static char g_crash_part[520];
static char g_capture_path[512];
static char g_version[80];
static pid_t g_game_thread;
static uintptr_t g_stack_low;
static uintptr_t g_stack_high;

static char g_notes[NOTE_COUNT][NOTE_SIZE];
static atomic_uint g_note_count;
/* The game thread fills one while the other can be read. */
static char g_states[2][STATE_SIZE];
static atomic_int g_state;

static _Atomic int64_t g_last_frame;
static atomic_int g_captured;
static atomic_flag g_crashed = ATOMIC_FLAG_INIT;

static int64_t now_ms(void)
{
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now); /* Java's SystemClock.uptimeMillis() */
  return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

/* ---- Writing from a signal handler ---------------------------------------- */

static void put(int file, const char *text)
{
  size_t length = strlen(text);
  while (length > 0) {
    const ssize_t written = write(file, text, length);
    if (written <= 0)
      return;
    text += written;
    length -= (size_t)written;
  }
}

static void put_number(int file, uintptr_t value, unsigned base)
{
  char text[32];
  char *end = text + sizeof(text) - 1;
  *end = '\0';
  do {
    *--end = "0123456789abcdef"[value % base];
    value /= base;
  } while (value != 0);
  put(file, end);
}

static void put_address(int file, uintptr_t address)
{
  for (int i = 0; i < g_module_count; ++i)
    if (address >= g_modules[i].start && address < g_modules[i].end) {
      const char *name = strrchr(g_modules[i].name, '/');
      put(file, name ? name + 1 : g_modules[i].name);
      put(file, "+0x");
      put_number(file, address - g_modules[i].base, 16);
      put(file, "\n");
      return;
    }
  put(file, "?\n"); /* an address alone says nothing, and differs every time */
}

static uintptr_t without_pac(uintptr_t address)
{
#ifdef __aarch64__
  return address & 0x0000ffffffffffffULL; /* return addresses may be signed */
#else
  return address;
#endif
}

static void put_stack(int file, const ucontext_t *context)
{
  uintptr_t frame = 0;
  put(file, "stack:\n");
#if defined(__aarch64__)
  put_address(file, (uintptr_t)context->uc_mcontext.pc);
  put_address(file, without_pac((uintptr_t)context->uc_mcontext.regs[30]));
  frame = (uintptr_t)context->uc_mcontext.regs[29];
#elif defined(__x86_64__)
  put_address(file, (uintptr_t)context->uc_mcontext.gregs[REG_RIP]);
  frame = (uintptr_t)context->uc_mcontext.gregs[REG_RBP];
#elif defined(__arm__)
  put_address(file, context->uc_mcontext.arm_pc);
  put_address(file, context->uc_mcontext.arm_lr);
#else
  (void)context;
#endif
  /* Each frame starts with the caller's frame and the return address. */
  for (int i = 0; i < MAX_FRAMES; ++i) {
    const uintptr_t *link = (const uintptr_t *)frame;
    if (frame < g_stack_low || frame + 2 * sizeof(uintptr_t) > g_stack_high ||
        frame % sizeof(uintptr_t) != 0)
      break;
    put_address(file, without_pac(link[1]));
    if (link[0] <= frame)
      break;
    frame = link[0];
  }
}

static void put_details(int file, const ucontext_t *context, bool on_game_thread)
{
  const unsigned notes = atomic_load(&g_note_count);
  if (on_game_thread)
    put_stack(file, context);
  else
    put(file, "stack: another thread\n");
  for (unsigned i = notes > NOTE_COUNT ? notes - NOTE_COUNT : 0; i < notes; ++i) {
    put(file, "note: ");
    put(file, g_notes[i % NOTE_COUNT]);
    put(file, "\n");
  }
  put(file, g_states[atomic_load(&g_state)]);
}

static void on_crash(int signal, siginfo_t *info, void *context)
{
  int index = 0;
  while (CRASH_SIGNALS[index] != signal)
    ++index;
  if (!atomic_flag_test_and_set(&g_crashed)) {
    const int file = open(g_crash_part, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (file >= 0) {
      put(file, "kind: crash\nversion: ");
      put(file, g_version);
      put(file, "\nsignal: ");
      put_number(file, (uintptr_t)signal, 10);
      put(file, "\n");
      if (signal == SIGSEGV || signal == SIGBUS) {
        put(file, "address: 0x");
        put_number(file, (uintptr_t)info->si_addr, 16);
        put(file, "\n");
      }
      put_details(file, (const ucontext_t *)context, gettid() == g_game_thread);
      close(file);
      rename(g_crash_part, g_crash_path);
    }
  }
  /* Then what would have happened without us: Android closes the app. A signal
   * from kill() or abort() does not come back by itself. */
  sigaction(signal, &g_previous[index], NULL);
  if (info->si_code <= 0)
    syscall(SYS_tgkill, getpid(), gettid(), signal);
}

static void on_capture(int signal, siginfo_t *info, void *context)
{
  const int saved_errno = errno;
  const int file = open(g_capture_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
  (void)signal;
  (void)info;
  if (file >= 0) {
    put(file, "version: ");
    put(file, g_version);
    put(file, "\n");
    put_details(file, (const ucontext_t *)context, true);
    close(file);
  }
  atomic_store(&g_captured, 1);
  errno = saved_errno;
}

/* ---- Preparing ------------------------------------------------------------ */

static int remember_module(struct dl_phdr_info *info, size_t size, void *data)
{
  (void)size;
  (void)data;
  for (int i = 0; i < info->dlpi_phnum && g_module_count < MAX_MODULES; ++i)
    if (info->dlpi_phdr[i].p_type == PT_LOAD && (info->dlpi_phdr[i].p_flags & PF_X)) {
      Module *module = &g_modules[g_module_count++];
      module->base = info->dlpi_addr;
      module->start = info->dlpi_addr + info->dlpi_phdr[i].p_vaddr;
      module->end = module->start + info->dlpi_phdr[i].p_memsz;
      module->name = info->dlpi_name ? info->dlpi_name : "?";
    }
  return 0;
}

void shandalar_report_install(void)
{
  static char signal_stack[64 * 1024]; /* the game's own may be what ran out */
  const char *folder = SDL_getenv("SHANDALAR_REPORT_DIR");
  struct sigaction action;
  stack_t stack = {0};
  pthread_attr_t attributes;
  if (!folder || !*folder)
    return;
  SDL_snprintf(g_crash_path, sizeof(g_crash_path), "%s/crash.txt", folder);
  SDL_snprintf(g_crash_part, sizeof(g_crash_part), "%s.part", g_crash_path);
  if (SDL_getenv("SHANDALAR_VERSION"))
    SDL_strlcpy(g_version, SDL_getenv("SHANDALAR_VERSION"), sizeof(g_version));
  g_game_thread = gettid();
  if (pthread_getattr_np(pthread_self(), &attributes) == 0) {
    void *low = NULL;
    size_t size = 0;
    pthread_attr_getstack(&attributes, &low, &size);
    g_stack_low = (uintptr_t)low;
    g_stack_high = g_stack_low + size;
    pthread_attr_destroy(&attributes);
  }
  dl_iterate_phdr(remember_module, NULL);
  stack.ss_sp = signal_stack;
  stack.ss_size = sizeof(signal_stack);
  sigaltstack(&stack, NULL);
  SDL_zero(action);
  action.sa_flags = SA_SIGINFO | SA_ONSTACK;
  sigfillset(&action.sa_mask);
  action.sa_sigaction = on_crash;
  for (size_t i = 0; i < SDL_arraysize(CRASH_SIGNALS); ++i)
    sigaction(CRASH_SIGNALS[i], &action, &g_previous[i]);
  action.sa_flags |= SA_RESTART;
  action.sa_sigaction = on_capture;
  sigaction(CAPTURE_SIGNAL, &action, NULL);
  atomic_store(&g_last_frame, now_ms());
}

void shandalar_report_note(const char *text)
{
  const unsigned index = atomic_load(&g_note_count);
  char *note = g_notes[index % NOTE_COUNT];
  SDL_strlcpy(note, text, NOTE_SIZE);
  for (; *note; ++note)
    if (*note == '\n' || *note == '\r')
      *note = ' ';
  atomic_store(&g_note_count, index + 1);
}

static void add(char *state, const char *format, ...)
{
  const size_t used = SDL_strlen(state);
  va_list args;
  va_start(args, format);
  SDL_vsnprintf(state + used, STATE_SIZE - used, format, args);
  va_end(args);
}

static const char *card_name(int player, int card)
{
  int type;
  if (player < 0 || player > 1 || card < 0 || card > 150)
    return "-";
  type = global_card_instances[player][card].internal_card_id;
  return type >= 0 ? global_cards_data[type].name : "-";
}

static void describe_state(void)
{
  const int index = 1 - atomic_load(&g_state);
  char *state = g_states[index];
  state[0] = '\0';
  add(state, "after: %d s\n", (int)(SDL_GetTicks() / 1000));
  if (g_active_cards_count[0] > 0 || g_active_cards_count[1] > 0) {
    add(state, "duel: turn of player %d, phase 0x%x, life %d/%d, computer thinking %d\n",
        g_current_turn, (unsigned)g_current_phase, g_life[0], g_life[1],
        g_duel_ai_mode_state == 1);
    for (int i = 0; i < g_stack_size && i < 32; ++i)
      add(state, "on the stack: %s\n",
          card_name(global_stack_cards[i].player, global_stack_cards[i].card));
    for (int player = 0; player < 2; ++player) {
      add(state, "in play, player %d:", player);
      for (int card = 0; card < g_active_cards_count[player] && card < 151; ++card)
        if (global_card_instances[player][card].internal_card_id >= 0 &&
            (global_card_instances[player][card].state & STATE_IN_PLAY))
          add(state, " %s;", card_name(player, card));
      add(state, "\n");
    }
  }
  atomic_store(&g_state, index);
}

void shandalar_report_heartbeat(void)
{
  static int64_t described;
  const int64_t now = now_ms();
  atomic_store(&g_last_frame, now);
  if (now - described >= 1000) {
    described = now;
    describe_state();
  }
}

void shandalar_report_by_player(void)
{
  JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
  jobject activity = (jobject)SDL_GetAndroidActivity();
  if (env && activity) {
    jclass type = (*env)->GetObjectClass(env, activity);
    jmethodID method = (*env)->GetMethodID(env, type, "reportProblem", "()V");
    if (method)
      (*env)->CallVoidMethod(env, activity, method);
    if ((*env)->ExceptionCheck(env))
      (*env)->ExceptionClear(env);
    (*env)->DeleteLocalRef(env, type);
    (*env)->DeleteLocalRef(env, activity);
  }
}

/* ---- For GameActivity ----------------------------------------------------- */

/* When the game last looked for input, in uptimeMillis(); 0 before it starts. */
JNIEXPORT jlong JNICALL Java_dev_shandalar_GameActivity_nativeLastFrame(JNIEnv *env, jclass type)
{
  (void)env;
  (void)type;
  return (jlong)atomic_load(&g_last_frame);
}

/* Writes what the game is doing right now to a file. Not on its own thread. */
JNIEXPORT jboolean JNICALL Java_dev_shandalar_GameActivity_nativeCapture(JNIEnv *env, jclass type,
                                                                         jstring path)
{
  const char *text = (*env)->GetStringUTFChars(env, path, NULL);
  (void)type;
  if (!text || g_game_thread == 0)
    return JNI_FALSE;
  SDL_strlcpy(g_capture_path, text, sizeof(g_capture_path));
  (*env)->ReleaseStringUTFChars(env, path, text);
  atomic_store(&g_captured, 0);
  if (syscall(SYS_tgkill, getpid(), g_game_thread, CAPTURE_SIGNAL) != 0)
    return JNI_FALSE;
  for (int i = 0; i < 100 && !atomic_load(&g_captured); ++i)
    usleep(5000);
  return atomic_load(&g_captured) ? JNI_TRUE : JNI_FALSE;
}
#endif
