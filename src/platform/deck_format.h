#ifndef SHANDALAR_DECK_FORMAT_H
#define SHANDALAR_DECK_FORMAT_H

#include <stddef.h>

/* Reads deck lists from Manalink and other Magic programs, matches them to the
 * game's cards and writes them back out. Card names are passed in by the
 * caller, so none of this needs a running game. All strings are UTF-8 unless
 * a function says otherwise. */

#ifdef __cplusplus
extern "C" {
#endif

/* The longest deck name the game's dialogs show whole. */
#define SHANDALAR_DECK_NAME_LIMIT 29

typedef struct ShandalarDeckEntry {
  char name[128]; /* as the list wrote it */
  int count;
  int card_id; /* -1 when the game has no such card */
  int sideboard;
} ShandalarDeckEntry;

typedef struct ShandalarDeck {
  char title[128];       /* the name the list gives itself, or empty */
  char description[64];  /* Manalink header only */
  char comments[420];    /* Manalink header only */
  const char *format;    /* "Manalink", "MTG Arena text", ... */
  ShandalarDeckEntry *entries;
  int entry_count;
  int entry_capacity;
} ShandalarDeck;

typedef struct ShandalarCardIndex ShandalarCardIndex;

ShandalarCardIndex *shandalar_card_index_create(void);
void shandalar_card_index_destroy(ShandalarCardIndex *index);
/* `name` may be UTF-8 or Windows-1252. The lowest ID wins a shared name. */
void shandalar_card_index_add(ShandalarCardIndex *index, const char *name, int card_id);
/* -1 if there is no such card. Double-faced cards match by their front face. */
int shandalar_card_index_find(ShandalarCardIndex *index, const char *name);
const char *shandalar_card_index_name(ShandalarCardIndex *index, int card_id);

/* False if the bytes are not a deck list. `file_name` helps tell formats
 * apart and may be NULL. */
int shandalar_deck_read(const void *data, size_t size, const char *file_name, ShandalarDeck *deck);
void shandalar_deck_free(ShandalarDeck *deck);

/* Set every entry's card_id and merge entries for the same card. */
void shandalar_deck_match(ShandalarDeck *deck, ShandalarCardIndex *index);
/* Cards in the main deck that the game has, and that it doesn't. */
void shandalar_deck_totals(const ShandalarDeck *deck, int *found, int *missing);

/* A Manalink .dck of the matched main deck, in Windows-1252 with CRLF. Free
 * with SDL_free. `name` must be from shandalar_deck_clean_name. */
char *shandalar_deck_write_dck(const ShandalarDeck *deck, ShandalarCardIndex *index,
                               const char *name, const char *description,
                               const char *date, const char *comments, size_t *size);
/* "4 Lightning Bolt" lines, which most programs read. Free with SDL_free. */
char *shandalar_deck_write_text(const ShandalarDeck *deck, ShandalarCardIndex *index);

/* A deck name that is safe as a file name and fits the game: ASCII, no dots,
 * at most SHANDALAR_DECK_NAME_LIMIT characters. */
void shandalar_deck_clean_name(const char *title, char *out, size_t out_size);
/* UTF-8 from a game string, which is Windows-1252. */
void shandalar_deck_to_utf8(const char *text, char *out, size_t out_size);

#ifdef __cplusplus
}
#endif

#endif
