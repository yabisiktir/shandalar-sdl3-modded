#include "decks_share.h"

#include <SDL3/SDL.h>

namespace {

SDL_Mutex *g_lock;
std::vector<ShandalarPickedFile> g_queue;
bool g_done;

void lock(void)
{
  /* The first call is from the game's own thread, before any picker is open. */
  if (!g_lock)
    g_lock = SDL_CreateMutex();
  SDL_LockMutex(g_lock);
}

} // namespace

extern "C" void shandalar_decks_picked(const char *name, const void *bytes, size_t size)
{
  if (!name || !bytes)
    return;
  lock();
  g_queue.push_back({name, std::string((const char *)bytes, size)});
  SDL_UnlockMutex(g_lock);
}

extern "C" void shandalar_decks_pick_done(void)
{
  lock();
  g_done = true;
  SDL_UnlockMutex(g_lock);
}

bool shandalar_decks_take_picked(std::vector<ShandalarPickedFile> &files)
{
  bool done;
  lock();
  done = g_done;
  if (done) {
    files.swap(g_queue);
    g_queue.clear();
    g_done = false;
  }
  SDL_UnlockMutex(g_lock);
  return done;
}

#if !defined(SHANDALAR_MOBILE)

namespace {

const SDL_DialogFileFilter kDeckFiles[] = {
    {"Decks and zips", "dck;mwdeck;mtga;cod;dek;dec;txt;zip"}, {"All files", "*"}};

SDL_Window *game_window(void)
{
  int count = 0;
  SDL_Window **windows = SDL_GetWindows(&count);
  SDL_Window *window = windows && count ? windows[0] : nullptr;
  SDL_free(windows);
  return window;
}

void SDLCALL opened(void *, const char *const *paths, int)
{
  if (!paths)
    SDL_Log("Decks: the file picker failed: %s", SDL_GetError());
  for (; paths && *paths; ++paths) {
    size_t size = 0;
    void *bytes = SDL_LoadFile(*paths, &size);
    const char *name = *paths;
    for (const char *c = *paths; *c; ++c)
      if (*c == '/' || *c == '\\')
        name = c + 1;
    if (bytes)
      shandalar_decks_picked(name, bytes, size);
    SDL_free(bytes);
  }
  shandalar_decks_pick_done();
}

struct Saving {
  std::string path; /* offered to the player */
  std::string bytes;
};

void SDLCALL saved(void *context, const char *const *paths, int)
{
  Saving *saving = (Saving *)context;
  if (!paths)
    SDL_Log("Decks: the file picker failed: %s", SDL_GetError());
  else if (*paths && !SDL_SaveFile(*paths, saving->bytes.data(), saving->bytes.size()))
    SDL_Log("Decks: could not write %s: %s", *paths, SDL_GetError());
  delete saving;
}

} // namespace

extern "C" void shandalar_decks_pick_files(void)
{
  SDL_ShowOpenFileDialog(opened, nullptr, game_window(), kDeckFiles, SDL_arraysize(kDeckFiles),
                         nullptr, true);
}

extern "C" void shandalar_decks_share(const char *name, const void *bytes, size_t size)
{
  const char *documents = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
  Saving *saving = new Saving{std::string(documents ? documents : "") + name,
                              std::string((const char *)bytes, size)};
  SDL_ShowSaveFileDialog(saved, saving, game_window(), nullptr, 0, saving->path.c_str());
}

#endif

#ifdef SDL_PLATFORM_ANDROID

#include <jni.h>

namespace {

/* Call a method of the game's activity (GameActivity.java). */
void call_activity(const char *method, const char *signature, const jvalue *arguments)
{
  JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
  jobject activity = (jobject)SDL_GetAndroidActivity();
  if (!env || !activity)
    return;
  jclass type = env->GetObjectClass(activity);
  jmethodID id = env->GetMethodID(type, method, signature);
  if (id)
    env->CallVoidMethodA(activity, id, arguments);
  if (env->ExceptionCheck())
    env->ExceptionClear();
  env->DeleteLocalRef(type);
  env->DeleteLocalRef(activity);
}

std::string from_java(JNIEnv *env, jbyteArray array)
{
  const jsize length = env->GetArrayLength(array);
  std::string bytes((size_t)length, '\0');
  if (length)
    env->GetByteArrayRegion(array, 0, length, (jbyte *)&bytes[0]);
  return bytes;
}

jbyteArray to_java(JNIEnv *env, const void *bytes, size_t size)
{
  jbyteArray array = env->NewByteArray((jsize)size);
  if (array)
    env->SetByteArrayRegion(array, 0, (jsize)size, (const jbyte *)bytes);
  return array;
}

} // namespace

extern "C" JNIEXPORT void JNICALL Java_dev_shandalar_GameActivity_nativeDeckPicked(
    JNIEnv *env, jclass, jbyteArray name, jbyteArray bytes)
{
  const std::string file = from_java(env, name);
  const std::string data = from_java(env, bytes);
  shandalar_decks_picked(file.c_str(), data.data(), data.size());
}

extern "C" JNIEXPORT void JNICALL Java_dev_shandalar_GameActivity_nativeDeckPickDone(JNIEnv *, jclass)
{
  shandalar_decks_pick_done();
}

extern "C" void shandalar_decks_pick_files(void)
{
  call_activity("pickDecks", "()V", nullptr);
}

extern "C" void shandalar_decks_share(const char *name, const void *bytes, size_t size)
{
  JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
  if (!env)
    return;
  jvalue arguments[2];
  arguments[0].l = to_java(env, name, SDL_strlen(name));
  arguments[1].l = to_java(env, bytes, size);
  if (arguments[0].l && arguments[1].l)
    call_activity("saveDeck", "([B[B)V", arguments);
  env->DeleteLocalRef(arguments[0].l);
  env->DeleteLocalRef(arguments[1].l);
}

#endif
