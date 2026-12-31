#ifndef SHANDALAR_DECKS_SHARE_H
#define SHANDALAR_DECKS_SHARE_H

/* Getting deck files in and out of the game, with each platform's own file
 * picker and share sheet. Nothing here waits: what the player picks is queued
 * and the deck screens collect it on a later frame. */

#include <stddef.h>

#ifdef __cplusplus
#include <string>
#include <vector>

struct ShandalarPickedFile {
  std::string name;
  std::string bytes;
};

/* True once the player has picked (or cancelled, leaving `files` empty). */
bool shandalar_decks_take_picked(std::vector<ShandalarPickedFile> &files);

extern "C" {
#endif

/* Ask for deck files or a zip. */
void shandalar_decks_pick_files(void);
/* Offer `bytes` as a file called `name`: a save dialog, or the share sheet. */
void shandalar_decks_share(const char *name, const void *bytes, size_t size);

/* For the platform code behind shandalar_decks_pick_files, from any thread:
 * each file, then done. */
void shandalar_decks_picked(const char *name, const void *bytes, size_t size);
void shandalar_decks_pick_done(void);

#ifdef __cplusplus
}
#endif

#endif
