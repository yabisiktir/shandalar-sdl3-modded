/* Android parts of the SDL host; the Java side is in src/android. */
#ifdef __ANDROID__
#include "mobile_host.h"

#include <jni.h>

/* ---- Calls into GameActivity ---------------------------------------------- */

static bool clear_exception(JNIEnv *env)
{
  if (!(*env)->ExceptionCheck(env))
    return false;
  (*env)->ExceptionDescribe(env);
  (*env)->ExceptionClear(env);
  return true;
}

bool shandalar_mobile_file_dialog(bool save, const char *folder, const char *extension,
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

int shandalar_mobile_choose_item(const char *items, int current)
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

void shandalar_mobile_window_ready(SDL_Window *window)
{
  (void)window; /* zooming is GameActivity's */
}

bool shandalar_mobile_start_adventure(void)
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
