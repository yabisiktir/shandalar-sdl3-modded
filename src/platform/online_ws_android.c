/* online_ws.h on Android: the NDK has no TLS, so dev/shandalar/RelaySocket.java
 * holds the connection. */
#include <jni.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "platform/online_ws.h"

static jobject s_socket;
static jmethodID s_send, s_take, s_close;

static int failed(JNIEnv *env)
{
  if (!(*env)->ExceptionCheck(env))
    return 0;
  (*env)->ExceptionDescribe(env);
  (*env)->ExceptionClear(env);
  return 1;
}

int online_ws_open(const char *url)
{
  JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
  jobject activity, loader, socket;
  jclass type;
  jmethodID make;

  online_ws_close();
  if (env == NULL || (*env)->PushLocalFrame(env, 16) != 0)
    return 0;
  /* A native thread's FindClass may not see the app's classes, so ask the
     activity's loader. */
  activity = (jobject)SDL_GetAndroidActivity();
  type = (*env)->GetObjectClass(env, activity);
  loader = (*env)->CallObjectMethod(
      env, activity, (*env)->GetMethodID(env, type, "getClassLoader", "()Ljava/lang/ClassLoader;"));
  type = (*env)->GetObjectClass(env, loader);
  type = (jclass)(*env)->CallObjectMethod(
      env, loader, (*env)->GetMethodID(env, type, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;"),
      (*env)->NewStringUTF(env, "dev.shandalar.RelaySocket"));
  if (failed(env) || type == NULL)
    goto out;
  make = (*env)->GetMethodID(env, type, "<init>", "(Ljava/lang/String;)V");
  s_send = (*env)->GetMethodID(env, type, "send", "([B)Z");
  s_take = (*env)->GetMethodID(env, type, "take", "()[B");
  s_close = (*env)->GetMethodID(env, type, "close", "()V");
  if (failed(env))
    goto out;
  socket = (*env)->NewObject(env, type, make, (*env)->NewStringUTF(env, url));
  if (!failed(env) && socket != NULL)
    s_socket = (*env)->NewGlobalRef(env, socket);
out:
  (*env)->PopLocalFrame(env, NULL);
  return s_socket != NULL;
}

int online_ws_send(uint8_t type, const void *data, uint32_t size)
{
  JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
  jbyteArray body;
  int sent = 0;

  if (env == NULL || s_socket == NULL || (*env)->PushLocalFrame(env, 4) != 0)
    return 0;
  body = (*env)->NewByteArray(env, (jsize)size + 1);
  if (body != NULL)
  {
    (*env)->SetByteArrayRegion(env, body, 0, 1, (const jbyte *)&type);
    if (size != 0)
      (*env)->SetByteArrayRegion(env, body, 1, (jsize)size, (const jbyte *)data);
    sent = (*env)->CallBooleanMethod(env, s_socket, s_send, body);
  }
  if (failed(env))
    sent = 0;
  (*env)->PopLocalFrame(env, NULL);
  return sent;
}

/* What take() puts first. */
enum { KIND_TEXT, KIND_BINARY, KIND_CLOSED };

int online_ws_take(int *is_text, uint8_t *type, void *data, uint32_t capacity, uint32_t *size)
{
  JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
  jbyteArray body;
  jbyte head[2] = {0, 0};
  jsize length, skip;
  int result = -1;

  if (env == NULL || s_socket == NULL || (*env)->PushLocalFrame(env, 4) != 0)
    return -1;
  body = (jbyteArray)(*env)->CallObjectMethod(env, s_socket, s_take);
  if (failed(env))
    goto out;
  if (body == NULL)
  {
    result = 0;
    goto out;
  }
  length = (*env)->GetArrayLength(env, body);
  if (length < 1)
    goto out;
  (*env)->GetByteArrayRegion(env, body, 0, length < 2 ? length : 2, head);
  if (head[0] == KIND_CLOSED)
    goto out;
  *is_text = head[0] == KIND_TEXT;
  skip = *is_text ? 1 : 2;
  if (length < skip || (uint32_t)(length - skip) > capacity)
    goto out;
  if (!*is_text)
    *type = (uint8_t)head[1];
  *size = (uint32_t)(length - skip);
  (*env)->GetByteArrayRegion(env, body, skip, length - skip, (jbyte *)data);
  result = 1;
out:
  (*env)->PopLocalFrame(env, NULL);
  return result;
}

void online_ws_close(void)
{
  JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
  if (env == NULL || s_socket == NULL)
    return;
  (*env)->CallVoidMethod(env, s_socket, s_close);
  failed(env);
  (*env)->DeleteGlobalRef(env, s_socket);
  s_socket = NULL;
}
