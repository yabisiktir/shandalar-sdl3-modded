#ifndef SHANDALAR_DECK_FOLDER_H
#define SHANDALAR_DECK_FOLDER_H

#include <stddef.h>

/* Where the player's decks are kept. The game folder's PlayDeck holds the decks
 * that came with the game data; decks the player makes or imports go to a
 * PlayDeck in their own folder, which updates leave alone. The file layer shows
 * the two as one folder, and a deck in the player's own folder wins over one of
 * the same name in the game folder. */

#ifdef __cplusplus
extern "C" {
#endif

/* The player's own PlayDeck, without a trailing slash; NULL if there is none.
 * It may not exist yet. */
const char *shandalar_deck_user_folder(void);

/* "SaveDecksInGameFolder:1" on the settings screen or in config.txt. */
int shandalar_deck_save_in_game(void);
/* Forget what config.txt said, after it may have changed. */
void shandalar_deck_reload_config(void);

/* For a deck file in a PlayDeck folder ("playdeck\\Name.dck"): where it is to
 * be opened, when that is the player's own folder. False leaves the path be. */
int shandalar_deck_redirect(const char *path, int for_write, char *out, size_t out_size);

/* Whether listing `directory` should also list the player's own decks. */
int shandalar_deck_is_playdeck_folder(const char *directory);

/* Whether the player made or imported the deck called `name` (no ".dck"): it
 * is in their folder, or they saved it in the game folder. */
int shandalar_deck_is_players(const char *name);
/* Put after the name of such a deck in the game's own lists (U+2022). */
#define SHANDALAR_DECK_MARK " \xe2\x80\xa2"
/* The decks saved in the game folder, one call each. */
void shandalar_deck_each_saved_in_game(void (*found)(const char *name, void *context),
                                       void *context);
void shandalar_deck_note_saved_in_game(const char *name, int saved);

/* The deck screens (import, export) belong to the program; the deck builder
 * offers them when they are there. */
enum { SHANDALAR_DECKS_LIBRARY, SHANDALAR_DECKS_IMPORT, SHANDALAR_DECKS_EXPORT };
/* `builder` is the deck builder's window when it asks, else NULL. */
typedef void (*ShandalarDeckScreens)(int screen, const char *deck_name, void *builder);
/* Sent to the deck builder as WM_COMMAND: open the deck named below. */
#define SHANDALAR_DECKS_OPEN_COMMAND 0x7D10
/* Sent to Magic Duel's window (WM_APP + 0x2D1): open the deck builder. */
#define SHANDALAR_DECKS_BUILDER_MESSAGE (0x8000 + 0x2D1)
void shandalar_deck_set_screens(ShandalarDeckScreens screens);
ShandalarDeckScreens shandalar_deck_screens(void);

/* The deck the deck builder should open with next; taking it forgets it. */
void shandalar_deck_edit_next(const char *name);
int shandalar_deck_take_edit_next(char *name, size_t name_size);

#ifdef __cplusplus
}
#endif

#endif
