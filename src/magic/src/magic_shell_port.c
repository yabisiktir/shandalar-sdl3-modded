/*
 * Port layer for the original Magic.exe shell; see magic_shell_port.h.
 */
#include "magic_shell_port.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ctype.h>
#include <time.h>

#include "manalinkinterface/manalinkinterface.h"
#include "platform/file_io.h"
#include <SDL3/SDL.h>

#undef LoadImage
HANDLE LoadImage(const char *path, HPALETTE palette, int unused_width, int unused_height);
extern char global_base_directory[0x105];

/* ---- Emulated threads ---------------------------------------------------- */

/* Thread, mutex and event handles all point at one of these. A thread runs
 * to completion inside _beginthread(ex), so every wait succeeds at once. */
typedef struct MagicShellHandle {
  unsigned int magic;
  DWORD exit_code;
} MagicShellHandle;

#define MAGIC_SHELL_HANDLE_MAGIC 0x4d534854u /* "MSHT" */

static MagicShellHandle *new_handle(DWORD exit_code)
{
  MagicShellHandle *handle = (MagicShellHandle *)calloc(1, sizeof(*handle));
  if (handle) {
    handle->magic = MAGIC_SHELL_HANDLE_MAGIC;
    handle->exit_code = exit_code;
  }
  return handle;
}

uintptr_t _beginthread(void (*start_address)(void *), unsigned stack_size, void *arglist)
{
  (void)stack_size;
  if (start_address)
    start_address(arglist);
  return 1;
}

uintptr_t _beginthreadex(void *security, unsigned stack_size,
                         unsigned (__stdcall *start_address)(void *), void *arglist,
                         unsigned initflag, unsigned *thrdaddr)
{
  DWORD exit_code = 0;
  (void)security;
  (void)stack_size;
  (void)initflag;
  if (thrdaddr)
    *thrdaddr = 1;
  if (start_address)
    exit_code = start_address(arglist);
  return (uintptr_t)new_handle(exit_code);
}

void _endthread(void)
{
}

void _endthreadex(unsigned retval)
{
  (void)retval;
}

DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds)
{
  (void)handle;
  (void)milliseconds;
  return WAIT_OBJECT_0;
}

BOOL ReleaseMutex(HANDLE mutex)
{
  (void)mutex;
  return TRUE;
}

HANDLE CreateMutexA(void *attributes, BOOL initial_owner, LPCSTR name)
{
  (void)attributes;
  (void)initial_owner;
  (void)name;
  return (HANDLE)new_handle(0);
}

BOOL GetExitCodeThread(HANDLE thread, DWORD *exit_code)
{
  MagicShellHandle *handle = (MagicShellHandle *)thread;
  if (!handle || handle->magic != MAGIC_SHELL_HANDLE_MAGIC || !exit_code)
    return FALSE;
  *exit_code = handle->exit_code;
  return TRUE;
}

BOOL SetThreadPriority(HANDLE thread, int priority)
{
  (void)thread;
  (void)priority;
  return TRUE;
}


/* ---- Opening files and programs -------------------------------------------- */

/* "file://" URL for a path, legacy backslashes made slashes. Relative paths
 * are taken from the working directory (the game folder). */
static int file_url(const char *path, char *url, size_t size)
{
  char absolute[1024];
  size_t used;
  const char *p;
  const int has_drive = isalpha((unsigned char)path[0]) && path[1] == ':';
  if (path[0] != '/' && path[0] != '\\' && !has_drive) {
    char *cwd = SDL_GetCurrentDirectory();
    if (!cwd)
      return 0;
    SDL_snprintf(absolute, sizeof(absolute), "%s%s", cwd, path);
    SDL_free(cwd);
    path = absolute;
  }
  /* "/dir/file" gives file:///dir/file; "C:/dir/file" needs the extra slash. */
  used = SDL_strlcpy(url, path[0] == '/' || path[0] == '\\' ? "file://" : "file:///", size);
  for (p = path; *p && used + 4 < size; ++p) {
    const unsigned char ch = (unsigned char)*p;
    if (ch == '\\')
      url[used++] = '/';
    else if (isalnum(ch) || SDL_strchr("/-_.~:", ch))
      url[used++] = (char)ch;
    else
      used += (size_t)SDL_snprintf(url + used, size - used, "%%%02X", ch);
  }
  if (*p)
    return 0;
  url[used] = '\0';
  return 1;
}

static int open_native_file(const char *path)
{
  char url[2048];
  while (path && *path == ' ')
    ++path;
  if (!path || !*path || !file_url(path, url, sizeof(url)))
    return 0;
  SDL_Log("Magic shell: opening %s", url);
  return SDL_OpenURL(url);
}

/* Start Shandalar from next to this program. */
static int open_shandalar(void)
{
  const char *base = SDL_GetBasePath();
  char path[1024];
#ifdef SDL_PLATFORM_MACOS
  char *bundle; /* base is ".../Magic Duel.app/Contents/Resources/" */
  if (!base)
    return 0;
  SDL_strlcpy(path, base, sizeof(path));
  bundle = SDL_strstr(path, ".app/Contents/");
  if (!bundle)
    return 0;
  *bundle = '\0';
  bundle = SDL_strrchr(path, '/');
  if (!bundle)
    return 0;
  bundle[1] = '\0';
  SDL_strlcat(path, "Shandalar.app", sizeof(path));
  if (!SDL_GetPathInfo(path, NULL))
    return 0;
  return open_native_file(path);
#else
  const char *args[3];
  SDL_Process *process;
  if (!base)
    return 0;
#ifdef _WIN32
  SDL_snprintf(path, sizeof(path), "%sshandalar.exe", base);
#else
  SDL_snprintf(path, sizeof(path), "%sshandalar", base);
#endif
  if (!SDL_GetPathInfo(path, NULL))
    return 0;
  args[0] = path;
  args[1] = global_base_directory; /* the same game data */
  args[2] = NULL;
  process = SDL_CreateProcess(args, false);
  if (!process) {
    SDL_Log("Magic shell: cannot start %s: %s", path, SDL_GetError());
    return 0;
  }
  SDL_DestroyProcess(process); /* it keeps running */
  return 1;
#endif
}

/* ---- Child processes and helpers ---------------------------------------- */

BOOL CreateProcessA(LPCSTR application, LPSTR command_line, void *process_attributes,
                    void *thread_attributes, BOOL inherit_handles, DWORD creation_flags,
                    void *environment, LPCSTR current_directory, STARTUPINFOA *startup,
                    PROCESS_INFORMATION *process)
{
  (void)application;
  (void)process_attributes;
  (void)thread_attributes;
  (void)inherit_handles;
  (void)creation_flags;
  (void)environment;
  (void)current_directory;
  (void)startup;
  if (process)
    memset(process, 0, sizeof(*process));
  /* "Write.exe ReadMe.txt": show the text file with the system's default app.
   * The handles stay NULL, so the shell does not wait. */
  if (command_line && SDL_strcasestr(command_line, "Write.exe ")) {
    open_native_file(SDL_strcasestr(command_line, "Write.exe ") + strlen("Write.exe "));
    return FALSE;
  }
  SDL_Log("Magic shell: not running %s", command_line ? command_line : "(null)");
  return FALSE;
}

UINT WinExec(LPCSTR command_line, UINT show)
{
  (void)show;
  /* "Shandalar.exe /MTGshell": start Shandalar from next to this program; the
   * shell then closes as it did on Windows. */
  if (command_line && SDL_strcasestr(command_line, "Shandalar.exe") && open_shandalar())
    return 33;
  SDL_Log("Magic shell: not running %s", command_line ? command_line : "(null)");
  return 2; /* ERROR_FILE_NOT_FOUND */
}

/* ---- Files -------------------------------------------------------------- */

BOOL SetFileAttributesA(LPCSTR path, DWORD attributes)
{
  (void)path;
  (void)attributes;
  return TRUE;
}

short GetFileTitleA(LPCSTR file, LPSTR title, WORD size)
{
  const char *name = file;
  const char *p;
  if (!file || !title || !size)
    return -1;
  for (p = file; *p; ++p)
    if (*p == '\\' || *p == '/' || *p == ':')
      name = p + 1;
  snprintf(title, size, "%s", name);
  return 0;
}

DWORD GetFileVersionInfoSizeA(LPCSTR filename, DWORD *handle)
{
  (void)filename;
  if (handle)
    *handle = 0;
  return 0;
}

BOOL GetFileVersionInfoA(LPCSTR filename, DWORD handle, DWORD length, void *data)
{
  (void)filename;
  (void)handle;
  (void)length;
  (void)data;
  return FALSE;
}

BOOL VerQueryValueA(const void *block, LPCSTR sub_block, void **buffer, UINT *length)
{
  (void)block;
  (void)sub_block;
  if (buffer)
    *buffer = NULL;
  if (length)
    *length = 0;
  return FALSE;
}

/* ---- ManaLink: never running, never an opponent ------------------------- */

BOOL InitFamInterfaceGpd(void) { return FALSE; }
BOOL CloseFamInterfaceGpd(void) { return TRUE; }
int FamInterface_Flush(void) { return 0; }
int FamInterface_SendPacket(void *packet_header, unsigned int packet_kind)
{
  (void)packet_header;
  (void)packet_kind;
  return 0;
}
int FamInterface_ReceivePacket(unsigned int packet_kind, void *packet_storage)
{
  (void)packet_kind;
  (void)packet_storage;
  return 0;
}
int FamInterface_WaitForOpponent(unsigned int wait_kind)
{
  (void)wait_kind;
  return 0;
}
int FamInterface_Taunt(void) { return 0; }
int FamInterface_SetDuelVersion(unsigned char major_version, unsigned char minor_version)
{
  (void)major_version;
  (void)minor_version;
  return 0;
}
int FamInterface_SetDuelState(int duel_state)
{
  (void)duel_state;
  return 0;
}
int FamInterface_GetDuelState(unsigned int *out_duel_state)
{
  if (out_duel_state)
    *out_duel_state = 0;
  return 0;
}
int FamInterface_PostDuelResult(unsigned int duel_result)
{
  (void)duel_result;
  return 0;
}
BOOL FamInterface_UpdateScreenName(void) { return FALSE; }
BOOL FamInterface_EndSession(void) { return TRUE; }
BOOL FamInterface_GoneToMovies(void) { return FALSE; }
unsigned int FamInterface_IsManaLinkRunning(void) { return 0; }
unsigned int FamInterface_IsNetworkAlive(void) { return 0; }
unsigned int FamInterface_IsNetworkTEN(void) { return 0; }
unsigned int FamInterface_IsHost(void) { return 0; }
int FamInterface_HasOpponent(void) { return 0; }
int FamInterface_SendFile(unsigned int file_kind, char *filename)
{
  (void)file_kind;
  (void)filename;
  return 0;
}

DWORD SuspendThread(HANDLE thread)
{
  (void)thread;
  return 0;
}

DWORD ResumeThread(HANDLE thread)
{
  (void)thread;
  return 0;
}

HANDLE CreateEventA(void *attributes, BOOL manual_reset, BOOL initial_state, LPCSTR name)
{
  (void)attributes;
  (void)manual_reset;
  (void)initial_state;
  (void)name;
  return (HANDLE)new_handle(0);
}

BOOL SetEvent(HANDLE event)
{
  (void)event;
  return TRUE;
}

BOOL ResetEvent(HANDLE event)
{
  (void)event;
  return TRUE;
}

/* ---- Bitmaps -------------------------------------------------------------- */

HBITMAP magic_shell_port_load_bitmap(const char *path)
{
  return path ? (HBITMAP)LoadImage(path, NULL, 0, 0) : NULL;
}

/* ---- Directory listing -------------------------------------------------- */

typedef struct MagicShellFind {
  intptr_t handle;
} MagicShellFind;

static void fill_find_data(WIN32_FIND_DATAA *data, const ShandalarFindData *found)
{
  memset(data, 0, sizeof(*data));
  data->dwFileAttributes = FILE_ATTRIBUTE_NORMAL;
  data->ftLastWriteTime.dwLowDateTime = (DWORD)found->time_write;
  data->ftLastWriteTime.dwHighDateTime = (DWORD)((Uint64)found->time_write >> 32);
  snprintf(data->cFileName, sizeof(data->cFileName), "%s", found->name);
}

HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *data)
{
  ShandalarFindData found;
  MagicShellFind *find;
  intptr_t handle = shandalar_io_findfirst(pattern, &found);
  if (handle == -1)
    return INVALID_HANDLE_VALUE;
  find = (MagicShellFind *)malloc(sizeof(*find));
  if (!find) {
    shandalar_io_findclose(handle);
    return INVALID_HANDLE_VALUE;
  }
  find->handle = handle;
  fill_find_data(data, &found);
  return (HANDLE)find;
}

BOOL FindNextFileA(HANDLE find_handle, WIN32_FIND_DATAA *data)
{
  ShandalarFindData found;
  MagicShellFind *find = (MagicShellFind *)find_handle;
  if (!find || find_handle == INVALID_HANDLE_VALUE)
    return FALSE;
  if (shandalar_io_findnext(find->handle, &found) != 0)
    return FALSE;
  fill_find_data(data, &found);
  return TRUE;
}

BOOL FindClose(HANDLE find_handle)
{
  MagicShellFind *find = (MagicShellFind *)find_handle;
  if (!find || find_handle == INVALID_HANDLE_VALUE)
    return FALSE;
  shandalar_io_findclose(find->handle);
  free(find);
  return TRUE;
}

BOOL DeleteFileA(LPCSTR path)
{
  char native[1024];
  size_t i;
  if (!path)
    return FALSE;
  snprintf(native, sizeof(native), "%s", path);
  for (i = 0; native[i]; ++i)
    if (native[i] == '\\')
      native[i] = '/';
  return remove(native) == 0;
}

/* ---- user32/gdi32 helpers ------------------------------------------------- */

BOOL SetRectEmpty(RECT *rect)
{
  if (!rect)
    return FALSE;
  memset(rect, 0, sizeof(*rect));
  return TRUE;
}

BOOL EqualRect(const RECT *first, const RECT *second)
{
  return first && second && first->left == second->left && first->top == second->top &&
         first->right == second->right && first->bottom == second->bottom;
}

/* Win32 accepts a single character in the low word as well as a string. */
LPSTR CharUpperA(LPSTR text)
{
  char *p;
  if (((uintptr_t)text >> 16) == 0)
    return (LPSTR)(uintptr_t)toupper((unsigned char)(uintptr_t)text);
  for (p = text; *p; ++p)
    *p = (char)toupper((unsigned char)*p);
  return text;
}

LPSTR CharLowerA(LPSTR text)
{
  char *p;
  if (((uintptr_t)text >> 16) == 0)
    return (LPSTR)(uintptr_t)tolower((unsigned char)(uintptr_t)text);
  for (p = text; *p; ++p)
    *p = (char)tolower((unsigned char)*p);
  return text;
}

BOOL IsCharAlphaNumericA(char ch)
{
  return isalnum((unsigned char)ch) != 0;
}

HCURSOR GetCursor(void)
{
  return LoadCursorA(NULL, IDC_ARROW);
}

BOOL ShowScrollBar(HWND window, int bar, BOOL show)
{
  (void)bar;
  if (!window)
    return FALSE;
  ShowWindow(window, show ? SW_SHOW : SW_HIDE);
  return TRUE;
}

/* The shim keeps no update regions: report the whole window as invalid. */
int GetUpdateRgn(HWND window, void *region, BOOL erase)
{
  RECT client;
  (void)erase;
  if (!region || !GetClientRect(window, &client))
    return 0; /* ERROR */
  SetRectRgn(region, client.left, client.top, client.right, client.bottom);
  return 2; /* SIMPLEREGION */
}

BOOL RectInRegion(void *region, const RECT *rect)
{
  (void)region;
  return rect != NULL;
}

LONG RegOpenKeyA(HKEY key, LPCSTR subkey, HKEY *result)
{
  return RegOpenKeyExA(key, subkey, 0, KEY_ALL_ACCESS, result);
}

#ifndef _WIN32
void _tzset(void)
{
  tzset();
}
#endif

/* ---- Open dialog ---------------------------------------------------------- */

SDL_Window *shandalar_host_sdl_window(void);

static SDL_AtomicInt g_open_dialog_state; /* 0 idle, 1 open, 2 done */
static char g_open_dialog_path[1024];

static void SDLCALL open_dialog_done(void *userdata, const char *const *files, int filter)
{
  (void)userdata;
  (void)filter;
  g_open_dialog_path[0] = '\0';
  if (files && files[0])
    SDL_strlcpy(g_open_dialog_path, files[0], sizeof(g_open_dialog_path));
  SDL_SetAtomicInt(&g_open_dialog_state, 2);
}

/* "Desc\0*.sav;*.gau\0...\0\0" -> SDL filters "sav;gau". */
static int convert_filters(const char *filter, SDL_DialogFileFilter *out, char storage[][128],
                           int capacity)
{
  int count = 0;
  while (filter && *filter && count < capacity) {
    const char *name = filter;
    const char *pattern = name + strlen(name) + 1;
    const char *p;
    size_t n = 0;
    if (!*pattern)
      break;
    for (p = pattern; *p && n + 1 < sizeof(storage[0]); ++p) {
      if (*p == '*' || *p == '.')
        continue;
      if (*p == ' ')
        continue;
      storage[count][n++] = *p;
    }
    storage[count][n] = '\0';
    out[count].name = name;
    out[count].pattern = n ? storage[count] : "*";
    ++count;
    filter = pattern + strlen(pattern) + 1;
  }
  return count;
}

BOOL GetOpenFileNameA(OPENFILENAMEA *open_file)
{
  SDL_DialogFileFilter filters[8];
  char storage[8][128];
  char initial[1024];
  int filter_count;
  size_t i;
  if (!open_file || !open_file->lpstrFile || open_file->nMaxFile == 0)
    return FALSE;
  filter_count = convert_filters(open_file->lpstrFilter, filters, storage, 8);
  initial[0] = '\0';
  if (open_file->lpstrInitialDir)
    SDL_strlcpy(initial, open_file->lpstrInitialDir, sizeof(initial));
  for (i = 0; initial[i]; ++i)
    if (initial[i] == '\\')
      initial[i] = '/';
  SDL_SetAtomicInt(&g_open_dialog_state, 1);
  SDL_ShowOpenFileDialog(open_dialog_done, NULL, shandalar_host_sdl_window(),
                         filter_count ? filters : NULL, filter_count,
                         initial[0] ? initial : NULL, false);
  while (SDL_GetAtomicInt(&g_open_dialog_state) != 2) {
    SDL_PumpEvents();
    SDL_Delay(10);
  }
  SDL_SetAtomicInt(&g_open_dialog_state, 0);
  if (!g_open_dialog_path[0])
    return FALSE;
  SDL_strlcpy(open_file->lpstrFile, g_open_dialog_path, open_file->nMaxFile);
  if (open_file->lpstrFileTitle && open_file->nMaxFileTitle)
    GetFileTitleA(g_open_dialog_path, open_file->lpstrFileTitle,
                  (WORD)open_file->nMaxFileTitle);
  return TRUE;
}

/* ---- Text-mode files ---------------------------------------------------- */

#ifndef _WIN32
#undef fopen
FILE *shandalar_fopen(const char *path, const char *mode);

FILE *magic_shell_fopen(const char *path, const char *mode)
{
  FILE *source;
  FILE *copy;
  int ch;
  int pending_cr = 0;
  if (!mode || mode[0] != 'r' || strchr(mode, 'b') || strchr(mode, '+'))
    return shandalar_fopen(path, mode);
  source = shandalar_fopen(path, "rb");
  if (!source)
    return NULL;
  copy = tmpfile();
  if (!copy) {
    fclose(source);
    return shandalar_fopen(path, mode);
  }
  while ((ch = fgetc(source)) != EOF) {
    if (pending_cr && ch != '\n')
      fputc('\r', copy);
    pending_cr = ch == '\r';
    if (!pending_cr)
      fputc(ch, copy);
  }
  if (pending_cr)
    fputc('\r', copy);
  fclose(source);
  rewind(copy);
  return copy;
}
#endif
