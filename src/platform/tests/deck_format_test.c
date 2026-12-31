#include "platform/deck_format.h"

#include <SDL3/SDL.h>
#include <stdio.h>

#define CHECK(expr) do { if (!(expr)) { \
  fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); return 1; } } while (0)

static const ShandalarDeckEntry *entry(const ShandalarDeck *deck, const char *name, int side)
{
  int i;
  for (i = 0; i < deck->entry_count; ++i)
    if (deck->entries[i].sideboard == side && SDL_strcasecmp(deck->entries[i].name, name) == 0)
      return &deck->entries[i];
  return NULL;
}

static int read(const char *text, const char *file_name, ShandalarDeck *deck)
{
  return shandalar_deck_read(text, SDL_strlen(text), file_name, deck);
}

static ShandalarCardIndex *cards(void)
{
  ShandalarCardIndex *index = shandalar_card_index_create();
  shandalar_card_index_add(index, "Forest", 4);
  shandalar_card_index_add(index, "Plains", 1);
  shandalar_card_index_add(index, "Fire // Ice", 5369);
  shandalar_card_index_add(index, "Delver of Secrets", 700);
  shandalar_card_index_add(index, "\xc6ther Vial", 900);        /* Windows-1252 */
  shandalar_card_index_add(index, "Lim-D\xfbl's Vault", 901);
  shandalar_card_index_add(index, "Forest", 9999); /* the lowest ID wins */
  return index;
}

static int matching(ShandalarCardIndex *index)
{
  CHECK(shandalar_card_index_find(index, "forest") == 4);
  CHECK(shandalar_card_index_find(index, "Fire/Ice") == 5369);
  CHECK(shandalar_card_index_find(index, "Fire // Ice") == 5369);
  CHECK(shandalar_card_index_find(index, "Delver of Secrets // Insectile Aberration") == 700);
  CHECK(shandalar_card_index_find(index, "Aether Vial") == 900);
  CHECK(shandalar_card_index_find(index, "\xc3\x86ther Vial") == 900); /* UTF-8 */
  CHECK(shandalar_card_index_find(index, "Lim-Dul\xe2\x80\x99s Vault") == 901);
  CHECK(shandalar_card_index_find(index, "Black Lotus") == -1);
  CHECK(SDL_strcmp(shandalar_card_index_name(index, 900), "\xc3\x86ther Vial") == 0);
  CHECK(shandalar_card_index_name(index, 5) == NULL);
  return 0;
}

static int arena(void)
{
  ShandalarDeck deck;
  CHECK(read("About\nName My Deck\n\nDeck\n4 Forest (XLN) 277\n2 Expansion // Explosion (GRN) 224\n"
             "1 Forest (M19) 1 *F*\n\nSideboard\n2 Plains (XLN) 1\n", "x.txt", &deck));
  CHECK(SDL_strcmp(deck.format, "MTG Arena text") == 0);
  CHECK(SDL_strcmp(deck.title, "My Deck") == 0);
  CHECK(deck.entry_count == 3);
  CHECK(entry(&deck, "Forest", 0)->count == 5);
  CHECK(entry(&deck, "Expansion // Explosion", 0)->count == 2);
  CHECK(entry(&deck, "Plains", 1)->count == 2);
  shandalar_deck_free(&deck);

  /* No headings: a blank line sets the sideboard off. */
  CHECK(read("4 Forest (XLN) 277\n1 Benalish Marshal (PDOM) 6p\n\n3 Unmoored Ego (GRN) 212\n",
             "x.mtga", &deck));
  CHECK(entry(&deck, "Benalish Marshal", 0) != NULL);
  CHECK(entry(&deck, "Unmoored Ego", 1)->count == 3);
  shandalar_deck_free(&deck);

  /* ...but not one that groups a plain list by card type. */
  CHECK(read("4 Forest\n\n4 Plains\n", "x.txt", &deck));
  CHECK(SDL_strcmp(deck.format, "Text list") == 0);
  CHECK(entry(&deck, "Plains", 0)->count == 4);
  shandalar_deck_free(&deck);

  CHECK(read("\xef\xbb\xbf" "20x Forest\r\n20 Plains\r\n\r\n15 Fire/Ice\r\n", NULL, &deck));
  CHECK(entry(&deck, "Forest", 0)->count == 20);
  CHECK(entry(&deck, "Fire/Ice", 1)->count == 15);
  shandalar_deck_free(&deck);
  return 0;
}

static int other_programs(void)
{
  ShandalarDeck deck;
  CHECK(read("// Deck file for Magic Workstation\n// NAME : WW Human\n// FORMAT : Standard\n"
             "        4 [M14] Mutavault\n        18 [UNH] Plains\nSB:  1 [DGM] Wear/Tear\n",
             "d.mwDeck", &deck));
  CHECK(SDL_strcmp(deck.format, "Magic Workstation") == 0);
  CHECK(SDL_strcmp(deck.title, "WW Human") == 0);
  CHECK(entry(&deck, "Plains", 0)->count == 18);
  CHECK(entry(&deck, "Wear/Tear", 1)->count == 1);
  shandalar_deck_free(&deck);

  CHECK(read("NAME:Dredge\n3 [RAV:230] Shambling Shell\nSB: 3 [NPH:118] Noxious Revival\n"
             "LAYOUT MAIN:(1,1)(NONE,false,50)|([RAV:230])\n", "d.dck", &deck));
  CHECK(SDL_strcmp(deck.format, "XMage") == 0);
  CHECK(SDL_strcmp(deck.title, "Dredge") == 0);
  CHECK(deck.entry_count == 2);
  shandalar_deck_free(&deck);

  CHECK(read("[shop]\nCredits=1200\n[metadata]\nName=Abzan Siege\nDeck Type=constructed\n[Main]\n"
             "6 Forest|KTK\n5 Plains|MIR|1\n1 Mer-ek Nightblade+|KTK\n[Sideboard]\n2 Duress|KTK\n",
             "d.dck", &deck));
  CHECK(SDL_strcmp(deck.format, "Forge") == 0);
  CHECK(SDL_strcmp(deck.title, "Abzan Siege") == 0);
  CHECK(entry(&deck, "Forest", 0)->count == 6);
  CHECK(entry(&deck, "Mer-ek Nightblade", 0) != NULL);
  CHECK(entry(&deck, "Duress", 1)->count == 2);
  CHECK(deck.entry_count == 4);
  shandalar_deck_free(&deck);

  CHECK(read("<?xml version=\"1.0\"?>\n<cockatrice_deck version=\"1\">\n <deckname>Elves &amp; Co</deckname>\n"
             " <zone name=\"main\">\n  <card number=\"12\" name=\"Forest\"/>\n"
             "  <card price=\"0\" name=\"Avacyn's Pilgrim\"/>\n </zone>\n <zone name=\"side\">\n"
             "  <card number=\"3\" name=\"War Priest of Thune\"/>\n </zone>\n</cockatrice_deck>\n",
             "d.cod", &deck));
  CHECK(SDL_strcmp(deck.format, "Cockatrice") == 0);
  CHECK(SDL_strcmp(deck.title, "Elves & Co") == 0);
  CHECK(entry(&deck, "Forest", 0)->count == 12);
  CHECK(entry(&deck, "Avacyn's Pilgrim", 0)->count == 1);
  CHECK(entry(&deck, "War Priest of Thune", 1)->count == 3);
  shandalar_deck_free(&deck);

  CHECK(read("<Deck xmlns:xsd=\"x\">\n <NetDeckID>0</NetDeckID>\n"
             " <Cards CatID=\"1\" Quantity=\"2\" Sideboard=\"false\" Name=\"Nezumi Shortfang\" />\n"
             " <Cards Sideboard=\"true\" Quantity=\"1\" CatID=\"2\" Name=\"Dead/Gone\" />\n</Deck>",
             "d.dek", &deck));
  CHECK(SDL_strcmp(deck.format, "Magic Online") == 0);
  CHECK(entry(&deck, "Nezumi Shortfang", 0)->count == 2);
  CHECK(entry(&deck, "Dead/Gone", 1)->count == 1);
  shandalar_deck_free(&deck);
  return 0;
}

static int not_decks(void)
{
  ShandalarDeck deck;
  CHECK(!read("Read me\nThese decks were made for fun.\n1 thing to know: they are old.\n"
              "Enjoy them.\n", "readme.txt", &deck));
  CHECK(!read("<html><body>no</body></html>", "x.htm", &deck));
  CHECK(!shandalar_deck_read("PK\3\4\0\0", 6, "x.zip", &deck));
  CHECK(!shandalar_deck_read("", 0, "empty", &deck));
  return 0;
}

static int manalink(ShandalarCardIndex *index)
{
  static const char kDeck[] =
      ";Old Deck\r\n;constructed\r\n;me\r\n;\r\n;1/1/2000\r\n;1\r\n;4th Edition\r\n;notes\r\n\r\n"
      ".4\t20\tForrest (misspelt)\r\n.123456\t4\tPlains\r\n.55\t2\tBlack Lotus\r\n.vNone\r\n.1\t9\tPlains\r\n";
  ShandalarDeck deck, again;
  char *written;
  size_t size;
  int found, missing;
  CHECK(read(kDeck, "Old Deck.dck", &deck));
  CHECK(SDL_strcmp(deck.format, "Manalink") == 0);
  CHECK(SDL_strcmp(deck.title, "Old Deck") == 0);
  CHECK(SDL_strcmp(deck.description, "constructed") == 0);
  CHECK(SDL_strcmp(deck.comments, "notes") == 0);
  CHECK(deck.entry_count == 3);
  shandalar_deck_match(&deck, index);
  shandalar_deck_totals(&deck, &found, &missing);
  CHECK(found == 24 && missing == 2);
  CHECK(entry(&deck, "Forrest (misspelt)", 0)->card_id == 4); /* by ID */
  CHECK(entry(&deck, "Plains", 0)->card_id == 1);             /* unknown ID, by name */

  written = shandalar_deck_write_dck(&deck, index, "New Deck", "A description that is too long",
                                     "31/12/2026", "from a test", &size);
  CHECK(written && size == SDL_strlen(written));
  CHECK(SDL_strncmp(written, ";New Deck\r\n;A description that \r\n", 32) == 0);
  CHECK(SDL_strstr(written, ";4th Edition\r\n;from a test\r\n\r\n.4\t20\tForest\r\n"));
  CHECK(!SDL_strstr(written, "Lotus"));
  CHECK(shandalar_deck_read(written, size, "New Deck.dck", &again));
  CHECK(again.entry_count == 2 && SDL_strcmp(again.title, "New Deck") == 0);
  SDL_free(written);
  shandalar_deck_free(&again);

  written = shandalar_deck_write_text(&deck, index);
  CHECK(SDL_strcmp(written, "20 Forest\n4 Plains\n2 Black Lotus\n") == 0);
  SDL_free(written);
  shandalar_deck_free(&deck);
  return 0;
}

static int names(void)
{
  char out[64];
  shandalar_deck_clean_name("M\xc3\xa1rton's Deck: v1.5 / Fire & Ice", out, sizeof(out));
  CHECK(SDL_strcmp(out, "Marton's Deck v15 - Fire and") == 0);
  CHECK(SDL_strlen(out) <= SHANDALAR_DECK_NAME_LIMIT);
  shandalar_deck_clean_name(" .. ", out, sizeof(out));
  CHECK(SDL_strcmp(out, "Imported deck") == 0);
  return 0;
}

/* With file names as arguments, print what each one reads as. */
static void report(int argc, char **argv)
{
  int i, j;
  for (i = 1; i < argc; ++i) {
    size_t size = 0;
    void *data = SDL_LoadFile(argv[i], &size);
    ShandalarDeck deck;
    if (data && shandalar_deck_read(data, size, argv[i], &deck)) {
      int count = 0, side = 0;
      for (j = 0; j < deck.entry_count; ++j)
        *(deck.entries[j].sideboard ? &side : &count) += deck.entries[j].count;
      printf("%s: %s \"%s\", %d cards + %d sideboard, first \"%s\"\n", argv[i], deck.format,
             deck.title, count, side, deck.entries[0].name);
      shandalar_deck_free(&deck);
    } else {
      printf("%s: not a deck\n", argv[i]);
    }
    SDL_free(data);
  }
}

int main(int argc, char **argv)
{
  ShandalarCardIndex *index;
  int failed;
  if (argc > 1) {
    report(argc, argv);
    return 0;
  }
  index = cards();
  failed = matching(index) || arena() || other_programs() || not_decks() || manalink(index) ||
           names();
  shandalar_card_index_destroy(index);
  if (!failed)
    puts("deck format tests passed");
  return failed;
}
