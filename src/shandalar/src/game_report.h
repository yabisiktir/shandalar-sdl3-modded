#ifndef SHANDALAR_ANDROID_REPORT_H
#define SHANDALAR_ANDROID_REPORT_H

/* Problem reports: what the game was doing when it crashed, froze, or when the
 * player says something is wrong. This side writes text files; CrashReports.java
 * shows them to the player and sends them. They hold no names, saves or other
 * personal data. */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* On the game's own thread, before the game starts. */
void shandalar_report_install(void);
/* The game is alive; call it for every round of input. */
void shandalar_report_heartbeat(void);
/* Something went wrong that the game noticed itself. The last few are kept. */
void shandalar_report_note(const char *text);
/* The player chose "Report a problem". */
void shandalar_report_by_player(void);

/* When the game last looked for input, in ms of CLOCK_MONOTONIC; 0 before. */
int64_t shandalar_report_last_frame(void);
/* Writes what the game is doing now to "path"; from any thread. */
bool shandalar_report_capture(const char *path);

#ifdef __cplusplus
}
#endif

#endif
