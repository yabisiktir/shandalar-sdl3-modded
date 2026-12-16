// -*- c-basic-offset: 2 -*-
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include "magic/src/duel_host.h"

#if defined(_WIN32)
#include <windows.h>

#ifndef CaptureStackBackTrace
/* This OS call takes plain values, never SDL compatibility handles. */
unsigned short WINAPI RtlCaptureStackBackTrace(DWORD FramesToSkip, DWORD FramesToCapture,
                                             void **BackTrace, DWORD *BackTraceHash);
#  define CaptureStackBackTrace RtlCaptureStackBackTrace
#endif
#elif defined(__ANDROID__)
/* libc's backtrace() needs Android 13. */
#define CaptureStackBackTrace(skip, count, frames, hash) ((void)(frames), 0)
#elif !defined(__EMSCRIPTEN__)
/* macOS and Linux: libc's backtrace() replaces the Win32 capture call. */
#include <execinfo.h>
#define CaptureStackBackTrace(skip, count, frames, hash) backtrace((frames), (count))
#endif

void popup(const char* title, const char* fmt, ...);
#ifdef SHANDALAR_MOBILE
void shandalar_report_note(const char *text);
#endif

void
show_backtrace(const char* title, const char* header)
{
  if (duel_host_is_headless()) {
    fprintf(stderr, "DUEL_ENGINE_ERROR: %s: %s\n", title, header);
    fflush(stderr);
    abort();
  }
#ifdef SHANDALAR_MOBILE
  char note[300];
  snprintf(note, sizeof(note), "%s: %s", title, header);
  shandalar_report_note(note); /* goes into the next problem report */
  return;
#endif
#ifndef __EMSCRIPTEN__
  void *frames[100];

  int numframes = CaptureStackBackTrace(0, 30, &frames[0], NULL);
#endif

  char buf[4000];
  char* p = &buf[0];
  p += sprintf(p, "%s\n", header);
  *p = 0;
#ifndef __EMSCRIPTEN__
  int i;
  for (i = 0; i < numframes; ++i)
	p += sprintf(p, "%d: 0x%p\n", i, frames[i]);
#else
  p += sprintf(p, "Native stack backtrace unavailable in WebAssembly.\n");
#endif

  FILE* f = fopen("dump.dmp", "w");
  if (f) {
    fprintf(f, "%s\n%s", title, buf);
    fclose(f);
  }

  p += sprintf(p, "\n"
			   "This information has been included in a file\n"
			   "\"dump.dmp\" in your Manalink program directory.\n"
			   "Please include it (NOT a screenshot) if you\n"
			   "report this bug.");

  popup(title, buf);
}

void
backtrace_and_abort(const char* header)
{
  show_backtrace("Assertion failed", header);
  abort();
}

void fatal(const char *fmt, ...)
{
  char buf[2000];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  backtrace_and_abort(buf);
}
