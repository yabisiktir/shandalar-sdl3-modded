#ifndef SHANDALAR_DECK_CARDS_H
#define SHANDALAR_DECK_CARDS_H

/* The game's cards as the deck screens need them. */

#include "platform/deck_format.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Every card a duel accepts, by name. Built once the card database is loaded. */
ShandalarCardIndex *shandalar_deck_cards(void);
int shandalar_deck_card_is_ante(int card_id);

enum {
  SHANDALAR_CARD_WHITE = 1,
  SHANDALAR_CARD_BLUE = 2,
  SHANDALAR_CARD_BLACK = 4,
  SHANDALAR_CARD_RED = 8,
  SHANDALAR_CARD_GREEN = 16
};
enum { SHANDALAR_CARD_SPELL, SHANDALAR_CARD_CREATURE, SHANDALAR_CARD_LAND };

/* The card's color (0 for none or several) and what sort of card it is. */
int shandalar_deck_card_color(int card_id);
int shandalar_deck_card_kind(int card_id);

#ifdef __cplusplus
}
#endif

#endif
