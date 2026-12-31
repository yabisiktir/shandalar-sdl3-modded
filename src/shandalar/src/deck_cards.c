#include "deck_cards.h"

#include "deckdll/src/card_db.h"

#include <stdbool.h>

extern int global_available_slots;
int IsCardAvailable(int card_id, int expansion);
bool check_ante(int card_id);

/* The same test as the duel screens' deck lists. */
static int playable(int card_id)
{
  return IsCardAvailable(card_id, 0) || IsCardAvailable(card_id, 1) ||
         IsCardAvailable(card_id, 2);
}

ShandalarCardIndex *shandalar_deck_cards(void)
{
  static ShandalarCardIndex *index;
  int id;
  if (!index && global_available_slots > 0) {
    index = shandalar_card_index_create();
    for (id = 0; id < global_available_slots; ++id)
      if (playable(id))
        shandalar_card_index_add(index, global_raw_cards_storage[id].full_name, id);
  }
  return index;
}

int shandalar_deck_card_is_ante(int card_id)
{
  return check_ante(card_id);
}

static const card_ptr_t *card(int card_id)
{
  return card_id >= 0 && card_id < global_available_slots ? &global_raw_cards_storage[card_id]
                                                          : NULL;
}

/* Cards.dat: 1 black, 2 blue, 3 artifact, 4 gold, 5 green, 6 land, 7 red,
 * 8 white; types 5 land and 7 creature. */
int shandalar_deck_card_color(int card_id)
{
  const card_ptr_t *found = card(card_id);
  switch (found ? (int)found->color : 0) {
  case 1: return SHANDALAR_CARD_BLACK;
  case 2: return SHANDALAR_CARD_BLUE;
  case 5: return SHANDALAR_CARD_GREEN;
  case 7: return SHANDALAR_CARD_RED;
  case 8: return SHANDALAR_CARD_WHITE;
  default: return 0;
  }
}

int shandalar_deck_card_kind(int card_id)
{
  const card_ptr_t *found = card(card_id);
  if (found && found->card_type == 7)
    return SHANDALAR_CARD_CREATURE;
  if (found && found->card_type == 5)
    return SHANDALAR_CARD_LAND;
  return SHANDALAR_CARD_SPELL;
}
