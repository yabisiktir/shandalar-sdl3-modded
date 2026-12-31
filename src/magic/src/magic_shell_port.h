/*
 * Port layer for the original Magic.exe shell (magic_shell_*.c, main.c) on
 * the SDL3 Win32 shim. Force-included into the shell sources only.
 *
 * - The shim has no threads. The shell's worker threads (AI deck building,
 *   simulated AI matches) run to completion when started, and waiting on
 *   them, on mutexes or on events returns at once.
 * - There is no ManaLink: the network interface reports no opponent.
 * - Write.exe opens the text file with the system's default app, Shandalar.exe
 *   starts this port's Shandalar; the other helpers (WinHelp, FaceMaker.exe,
 *   Tutorial.exe) are not run.
 */
#ifndef SHANDALAR_MAGIC_SHELL_PORT_H
#define SHANDALAR_MAGIC_SHELL_PORT_H

#ifndef MAGIC
#define MAGIC 1
#endif

/* sdl_main.c calls the shell's WinMain under this name. */
#define WinMain magic_shell_WinMain

/* As in gdi_compat.h: give the port's versions names of their own, so that on
 * Windows they neither clash with nor replace the system functions and CRT
 * threads that SDL and the C runtime link to. */
#define CharLowerA MagicShellCharLowerA
#define CharUpperA MagicShellCharUpperA
#define CreateEventA MagicShellCreateEventA
#define CreateMutexA MagicShellCreateMutexA
#define CreateProcessA MagicShellCreateProcessA
#define DeleteFileA MagicShellDeleteFileA
#define EqualRect MagicShellEqualRect
#define FindClose MagicShellFindClose
#define FindFirstFileA MagicShellFindFirstFileA
#define FindNextFileA MagicShellFindNextFileA
#define GetCursor MagicShellGetCursor
#define GetExitCodeThread MagicShellGetExitCodeThread
#define GetFileTitleA MagicShellGetFileTitleA
#define GetFileVersionInfoA MagicShellGetFileVersionInfoA
#define GetFileVersionInfoSizeA MagicShellGetFileVersionInfoSizeA
#define GetOpenFileNameA MagicShellGetOpenFileNameA
#define GetUpdateRgn MagicShellGetUpdateRgn
#define IsCharAlphaNumericA MagicShellIsCharAlphaNumericA
#define RectInRegion MagicShellRectInRegion
#define RegOpenKeyA MagicShellRegOpenKeyA
#define ReleaseMutex MagicShellReleaseMutex
#define ResetEvent MagicShellResetEvent
#define ResumeThread MagicShellResumeThread
#define SetEvent MagicShellSetEvent
#define SetFileAttributesA MagicShellSetFileAttributesA
#define SetRectEmpty MagicShellSetRectEmpty
#define SetThreadPriority MagicShellSetThreadPriority
#define ShowScrollBar MagicShellShowScrollBar
#define SuspendThread MagicShellSuspendThread
#define VerQueryValueA MagicShellVerQueryValueA
#define WaitForSingleObject MagicShellWaitForSingleObject
#define WinExec MagicShellWinExec
#define _beginthread MagicShell_beginthread
#define _beginthreadex MagicShell_beginthreadex
#define _endthread MagicShell_endthread
#define _endthreadex MagicShell_endthreadex

#include <windows.h>
#include <commdlg.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* <process.h> */
uintptr_t _beginthread(void (*start_address)(void *), unsigned stack_size, void *arglist);
uintptr_t _beginthreadex(void *security, unsigned stack_size,
                         unsigned (__stdcall *start_address)(void *), void *arglist,
                         unsigned initflag, unsigned *thrdaddr);
void _endthread(void);
void _endthreadex(unsigned retval);

/* Synchronization on emulated threads, mutexes and events. */
#ifndef WAIT_OBJECT_0
#define WAIT_OBJECT_0 0
#endif
#ifndef WAIT_TIMEOUT
#define WAIT_TIMEOUT 0x102
#endif
#ifndef INFINITE
#define INFINITE 0xFFFFFFFFu
#endif
DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds);
BOOL ReleaseMutex(HANDLE mutex);
HANDLE CreateMutexA(void *attributes, BOOL initial_owner, LPCSTR name);
BOOL GetExitCodeThread(HANDLE thread, DWORD *exit_code);
BOOL SetThreadPriority(HANDLE thread, int priority);
HANDLE GetCurrentThread(void);
#ifndef THREAD_PRIORITY_BELOW_NORMAL
#define THREAD_PRIORITY_BELOW_NORMAL (-1)
#endif

/* Child processes: the helpers of the original install are not available. */
typedef struct _STARTUPINFOA {
  DWORD cb;
  LPSTR lpReserved, lpDesktop, lpTitle;
  DWORD dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute;
  DWORD dwFlags;
  WORD wShowWindow, cbReserved2;
  BYTE *lpReserved2;
  HANDLE hStdInput, hStdOutput, hStdError;
} STARTUPINFOA;
typedef struct _PROCESS_INFORMATION {
  HANDLE hProcess, hThread;
  DWORD dwProcessId, dwThreadId;
} PROCESS_INFORMATION;
#define STARTF_USESHOWWINDOW 0x1
#define STARTF_USESIZE 0x2
#define STARTF_USEPOSITION 0x4
BOOL CreateProcessA(LPCSTR application, LPSTR command_line, void *process_attributes,
                    void *thread_attributes, BOOL inherit_handles, DWORD creation_flags,
                    void *environment, LPCSTR current_directory, STARTUPINFOA *startup,
                    PROCESS_INFORMATION *process);
UINT WinExec(LPCSTR command_line, UINT show);
BOOL WinHelpA(HWND window, LPCSTR help_file, UINT command, ULONG_PTR data);
UINT GetWindowsDirectoryA(LPSTR buffer, UINT size);
UINT GetDriveTypeA(LPCSTR root);
#ifndef DRIVE_CDROM
#define DRIVE_CDROM 5
#endif

/* Files */
BOOL SetFileAttributesA(LPCSTR path, DWORD attributes);
#ifndef FILE_ATTRIBUTE_NORMAL
#define FILE_ATTRIBUTE_NORMAL 0x80
#endif
BOOL GetOpenFileNameA(OPENFILENAMEA *open_file);
short GetFileTitleA(LPCSTR file, LPSTR title, WORD size);

/* Version resources: the port has none; callers keep empty strings. */
DWORD GetFileVersionInfoSizeA(LPCSTR filename, DWORD *handle);
BOOL GetFileVersionInfoA(LPCSTR filename, DWORD handle, DWORD length, void *data);
BOOL VerQueryValueA(const void *block, LPCSTR sub_block, void **buffer, UINT *length);

/* Misc. user32/kernel32 */
#ifndef CB_FINDSTRINGEXACT
#define CB_FINDSTRINGEXACT 0x0158
#endif
#ifndef WM_HELP
#define WM_HELP 0x0053
#endif
#ifndef IDC_WAIT
#define IDC_WAIT MAKEINTRESOURCEA(32514)
#endif
#ifndef FORMAT_MESSAGE_FROM_STRING
#define FORMAT_MESSAGE_FROM_STRING 0x00000400
#endif

#ifndef __min
#define __min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef __max
#define __max(a, b) (((a) > (b)) ? (a) : (b))
#endif

/* Missing user32/gdi32/kernel32 pieces */
#ifndef WM_SYSKEYUP
#define WM_SYSKEYUP 0x0105
#endif
#ifndef WM_SYSCHAR
#define WM_SYSCHAR 0x0106
#endif
#ifndef VK_INSERT
#define VK_INSERT 0x2D
#endif
#ifndef EN_KILLFOCUS
#endif
#ifndef CBN_SELENDOK
#define CBN_SELENDOK 9
#endif
#ifndef BS_RADIOBUTTON
#define BS_RADIOBUTTON 0x4
#endif
#ifndef BM_SETSTYLE
#define BM_SETSTYLE 0x00F4
#endif
#ifndef SBS_VERT
#define SBS_VERT 0x1
#endif
#ifndef HS_FDIAGONAL
#define HS_FDIAGONAL 2
#endif
#ifndef SC_MAXIMIZE
#define SC_MAXIMIZE 0xF030
#endif
#ifndef SC_CLOSE
#define SC_CLOSE 0xF060
#endif
#ifndef WM_ACTIVATEAPP
#define WM_ACTIVATEAPP 0x001C
#endif
typedef CRITICAL_SECTION *LPCRITICAL_SECTION;
typedef OPENFILENAMEA *LPOPENFILENAMEA;
BOOL SetRectEmpty(RECT *rect);
BOOL EqualRect(const RECT *first, const RECT *second);
LPSTR CharUpperA(LPSTR text);
LPSTR CharLowerA(LPSTR text);
BOOL IsCharAlphaNumericA(char ch);
HCURSOR GetCursor(void);
BOOL ShowScrollBar(HWND window, int bar, BOOL show);
int GetUpdateRgn(HWND window, void *region, BOOL erase);
BOOL RectInRegion(void *region, const RECT *rect);
LONG RegOpenKeyA(HKEY key, LPCSTR subkey, HKEY *result);
#ifndef _WIN32
void _tzset(void);
#endif
DWORD SuspendThread(HANDLE thread);
DWORD ResumeThread(HANDLE thread);
HANDLE CreateEventA(void *attributes, BOOL manual_reset, BOOL initial_state, LPCSTR name);
BOOL SetEvent(HANDLE event);
BOOL ResetEvent(HANDLE event);
BOOL DeleteFileA(LPCSTR path);

typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME_SHELL;
typedef struct _WIN32_FIND_DATAA {
  DWORD dwFileAttributes;
  FILETIME_SHELL ftCreationTime, ftLastAccessTime, ftLastWriteTime;
  DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1;
  CHAR cFileName[260];
  CHAR cAlternateFileName[14];
} WIN32_FIND_DATAA;
HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *data);
BOOL FindNextFileA(HANDLE find, WIN32_FIND_DATAA *data);
BOOL FindClose(HANDLE find);

/* The shell's DIB sections from BMP files, via the port's image loader. */
HBITMAP magic_shell_port_load_bitmap(const char *path);

/* Duel engine globals the shell shares with Magic.exe's duel. */
extern OPENFILENAMEA g_duel_save_game_openfilename;

/* Windows opens files in text mode unless the mode has "b": CRLF reads as
 * LF. The data files (decks, .txt) have CRLF line ends, which the shell's
 * fscanf/fgetc parsing expects to be stripped. */
#ifndef _WIN32
#include <stdio.h>
#include "platform/legacy_io.h"
FILE *magic_shell_fopen(const char *path, const char *mode);
#undef fopen
#define fopen magic_shell_fopen
#else
/* The player's own decks are outside the game folder (deck_folder.h). */
#include <stdio.h>
FILE *magic_shell_fopen(const char *path, const char *mode);
#undef fopen
#define fopen magic_shell_fopen
#endif

/* A "thread" whose work is done a step at a time from a window's timer. Until
 * it is finished, polling its handle (WaitForSingleObject(handle, 0)) times
 * out as it would for a running thread. */
HANDLE magic_shell_start_stepped_thread(void);
void magic_shell_finish_stepped_thread(void);

/* Double-clicking a Load button resumes the autosave. The shim reports the
 * second click as another BN_CLICKED; take it off the queue. */
BOOL magic_shell_button_clicked_again(HWND page, UINT button_id);

/* The shell's own minimize/maximize buttons act on the SDL window. */
void shandalar_host_toggle_fullscreen(void);
void shandalar_host_minimize(void);

/* Registered with the Win32 shim before the shell's WinMain runs. */
void magic_shell_register_resources(void);
int magic_shell_port_main(HINSTANCE instance, int show, int argc, char **argv);

#ifdef __cplusplus
}
#endif

#endif
