// Platform headers stay separate from the game's Win32 compatibility types.
#include <string>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#elif defined(__ANDROID__)
#include <SDL3/SDL_system.h>
#include <jni.h>
#elif defined(__APPLE__)
#include <TargetConditionals.h>
#include <stdlib.h>
#if TARGET_OS_IPHONE
extern "C" int shandalar_ios_download(const char *url, size_t limit, void **data, size_t *size);
#else
#include <curl/curl.h>
#endif
#else
#include <curl/curl.h>
#endif

static constexpr size_t limit = 4 * 1024 * 1024;
#ifdef _WIN32
struct InternetHandle {
    HINTERNET value;
    ~InternetHandle() { if (value) WinHttpCloseHandle(value); }
};

bool download_crop(const std::string& url, std::vector<char>& bytes)
{
    InternetHandle session{WinHttpOpen(L"ShandalarSDL/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                      nullptr, nullptr, 0)};
    if (!session.value) return false;
    WinHttpSetTimeouts(session.value, 5000, 5000, 10000, 10000);
    InternetHandle host{WinHttpConnect(session.value, L"cards.scryfall.io", INTERNET_DEFAULT_HTTPS_PORT, 0)};
    if (!host.value) return false;
    std::wstring path(url.begin() + url.find('/', 8), url.end());
    InternetHandle request{WinHttpOpenRequest(host.value, L"GET", path.c_str(), nullptr,
                                             nullptr, nullptr, WINHTTP_FLAG_SECURE)};
    DWORD status = 0, size = sizeof(status), policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!request.value ||
        !WinHttpSetOption(request.value, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy)) ||
        !WinHttpSendRequest(request.value, L"Accept: image/jpeg\r\n", -1L, nullptr, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.value, nullptr) ||
        !WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             nullptr, &status, &size, nullptr) || status != 200) return false;
    char buffer[16384];
    DWORD n;
    while (WinHttpReadData(request.value, buffer, sizeof(buffer), &n)) {
        if (!n) return true;
        if (bytes.size() + n > limit) return false;
        bytes.insert(bytes.end(), buffer, buffer + n);
    }
    return false;
}
#elif defined(__ANDROID__)
static bool java_failed(JNIEnv *env)
{
    if (!env->ExceptionCheck()) return false;
    env->ExceptionClear();
    return true;
}

static bool read_url(JNIEnv *env, const std::string& url, std::vector<char>& bytes)
{
    jclass url_class = env->FindClass("java/net/URL");
    jclass http = env->FindClass("java/net/HttpURLConnection");
    jclass input = env->FindClass("java/io/InputStream");
    if (java_failed(env)) return false;
    jobject address = env->NewObject(url_class, env->GetMethodID(url_class, "<init>", "(Ljava/lang/String;)V"),
                                     env->NewStringUTF(url.c_str()));
    if (java_failed(env)) return false;
    jobject connection = env->CallObjectMethod(
        address, env->GetMethodID(url_class, "openConnection", "()Ljava/net/URLConnection;"));
    if (java_failed(env) || !connection) return false;

    env->CallVoidMethod(connection, env->GetMethodID(http, "setConnectTimeout", "(I)V"), 10000);
    env->CallVoidMethod(connection, env->GetMethodID(http, "setReadTimeout", "(I)V"), 20000);
    env->CallVoidMethod(connection, env->GetMethodID(http, "setInstanceFollowRedirects", "(Z)V"), JNI_FALSE);
    jmethodID set_header = env->GetMethodID(http, "setRequestProperty",
                                            "(Ljava/lang/String;Ljava/lang/String;)V");
    env->CallVoidMethod(connection, set_header, env->NewStringUTF("User-Agent"),
                        env->NewStringUTF("ShandalarSDL/1.0"));
    env->CallVoidMethod(connection, set_header, env->NewStringUTF("Accept"), env->NewStringUTF("image/jpeg"));

    bool ok = false;
    jint status = env->CallIntMethod(connection, env->GetMethodID(http, "getResponseCode", "()I"));
    if (!java_failed(env) && status == 200) {
        jobject stream = env->CallObjectMethod(
            connection, env->GetMethodID(http, "getInputStream", "()Ljava/io/InputStream;"));
        if (!java_failed(env) && stream) {
            jmethodID read = env->GetMethodID(input, "read", "([B)I");
            jbyteArray chunk = env->NewByteArray(16384);
            while (chunk) {
                jint n = env->CallIntMethod(stream, read, chunk);
                if (java_failed(env)) break;
                if (n < 0) { ok = true; break; }
                if (bytes.size() + n > limit) break;
                size_t at = bytes.size();
                bytes.resize(at + n);
                env->GetByteArrayRegion(chunk, 0, n, reinterpret_cast<jbyte*>(bytes.data() + at));
            }
            env->CallVoidMethod(stream, env->GetMethodID(input, "close", "()V"));
            java_failed(env);
        }
    }
    env->CallVoidMethod(connection, env->GetMethodID(http, "disconnect", "()V"));
    java_failed(env);
    return ok;
}

bool download_crop(const std::string& url, std::vector<char>& bytes)
{
    JNIEnv *env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env || env->PushLocalFrame(16) != 0) return false;
    bool ok = read_url(env, url, bytes);
    env->PopLocalFrame(nullptr);
    return ok;
}
#elif defined(__APPLE__) && TARGET_OS_IPHONE
bool download_crop(const std::string& url, std::vector<char>& bytes)
{
    void *data = nullptr;
    size_t size = 0;
    if (!shandalar_ios_download(url.c_str(), limit, &data, &size)) return false;
    bytes.assign(static_cast<char*>(data), static_cast<char*>(data) + size);
    free(data);
    return true;
}
#else
static size_t append_bytes(char *data, size_t size, size_t count, void *context)
{
    auto& bytes = *static_cast<std::vector<char>*>(context);
    size_t n = size * count;
    if (bytes.size() + n > limit) return 0;
    bytes.insert(bytes.end(), data, data + n);
    return n;
}

bool download_crop(const std::string& url, std::vector<char>& bytes)
{
    CURL *handle = curl_easy_init();
    if (!handle) return false;
    curl_easy_setopt(handle, CURLOPT_URL, url.c_str());
    curl_easy_setopt(handle, CURLOPT_USERAGENT, "ShandalarSDL/1.0");
    curl_easy_setopt(handle, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(handle, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, append_bytes);
    curl_easy_setopt(handle, CURLOPT_WRITEDATA, &bytes);
    bool ok = curl_easy_perform(handle) == CURLE_OK;
    curl_easy_cleanup(handle);
    return ok;
}
#endif
