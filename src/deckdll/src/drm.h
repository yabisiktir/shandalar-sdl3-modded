#ifndef SHANDALAR_DECK_DRM_H
#define SHANDALAR_DECK_DRM_H

#include "defs.h"

/* Nonzero (Magic Duel) makes IsCardAvailable also accept every card that
 * Cards.dat marks coded, beyond the original game's own list, as Manalink's
 * Magic.exe does. */
extern int g_drm_database_cards_available;
/* Optional: also accept a card the host's engine has rules for (Cards.dat's
 * coded list misses some, e.g. Cavern of Souls). */
extern int (*g_drm_card_has_rules)(int csvid);

int IsCardAvailable(csvid_t csvid, int expansion);
int is_card_available_in_expansion(unsigned int csvid, int expansion);
unsigned int HasExpansion(unsigned char expansion_mask);

#endif
