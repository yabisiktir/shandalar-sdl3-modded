#include "platform/deck_format.h"

#include <SDL3/SDL.h>
#include <string.h>

#define MAX_ENTRIES 1000
#define MAX_COUNT 999

/* ------------------------------------------------------------------ text */

static const Uint16 kCp1252High[32] = {
    0x20AC, 0x81,   0x201A, 0x192,  0x201E, 0x2026, 0x2020, 0x2021,
    0x2C6,  0x2030, 0x160,  0x2039, 0x152,  0x8D,   0x17D,  0x8F,
    0x90,   0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x2DC,  0x2122, 0x161,  0x203A, 0x153,  0x9D,   0x17E,  0x178};

/* The next character of UTF-8 text; a byte that is not UTF-8 is read as
 * Windows-1252, which the game's own files use. */
static Uint32 next_char(const char **cursor)
{
  const Uint8 *p = (const Uint8 *)*cursor;
  Uint32 c = p[0];
  int more = c >= 0xF0 && c < 0xF5 ? 3 : c >= 0xE0 && c < 0xF0 ? 2
             : c >= 0xC2 && c < 0xE0 ? 1 : 0;
  int i;
  for (i = 1; i <= more; ++i)
    if ((p[i] & 0xC0) != 0x80)
      more = 0;
  *cursor += 1 + more;
  if (more) {
    c &= 0x3F >> more;
    for (i = 1; i <= more; ++i)
      c = (c << 6) | (p[i] & 0x3F);
  } else if (c >= 0x80 && c < 0xA0) {
    c = kCp1252High[c - 0x80];
  }
  return c;
}

static size_t put_utf8(Uint32 c, char *out)
{
  if (c < 0x80) {
    out[0] = (char)c;
    return 1;
  }
  if (c < 0x800) {
    out[0] = (char)(0xC0 | (c >> 6));
    out[1] = (char)(0x80 | (c & 0x3F));
    return 2;
  }
  if (c < 0x10000) {
    out[0] = (char)(0xE0 | (c >> 12));
    out[1] = (char)(0x80 | ((c >> 6) & 0x3F));
    out[2] = (char)(0x80 | (c & 0x3F));
    return 3;
  }
  out[0] = (char)(0xF0 | (c >> 18));
  out[1] = (char)(0x80 | ((c >> 12) & 0x3F));
  out[2] = (char)(0x80 | ((c >> 6) & 0x3F));
  out[3] = (char)(0x80 | (c & 0x3F));
  return 4;
}

void shandalar_deck_to_utf8(const char *text, char *out, size_t out_size)
{
  size_t used = 0;
  if (!out_size)
    return;
  while (text && *text) {
    char encoded[4];
    const size_t length = put_utf8(next_char(&text), encoded);
    if (used + length >= out_size)
      break;
    SDL_memcpy(out + used, encoded, length);
    used += length;
  }
  out[used] = '\0';
}

static void to_cp1252(const char *text, char *out, size_t out_size)
{
  size_t used = 0;
  while (*text && used + 1 < out_size) {
    const Uint32 c = next_char(&text);
    int i;
    Uint8 byte = '?';
    if (c < 0x80 || (c >= 0xA0 && c <= 0xFF))
      byte = (Uint8)c;
    else
      for (i = 0; i < 32; ++i)
        if (kCp1252High[i] == c)
          byte = (Uint8)(0x80 + i);
    out[used++] = (char)byte;
  }
  out[used] = '\0';
}

/* The plain ASCII spelling of a character, as typed on an English keyboard. */
static const char *plain(Uint32 c, char single[2])
{
  static const char *const kLatin1[64] = {
      "A", "A", "A", "A", "A", "A", "Ae", "C", "E", "E", "E", "E", "I", "I", "I", "I",
      "D", "N", "O", "O", "O", "O", "O",  "x", "O", "U", "U", "U", "U", "Y", "Th", "ss",
      "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
      "d", "n", "o", "o", "o", "o", "o",  "-", "o", "u", "u", "u", "u", "y", "th", "y"};
  single[0] = (char)c;
  single[1] = '\0';
  if (c < 0x80)
    return single;
  if (c >= 0xC0 && c <= 0xFF)
    return kLatin1[c - 0xC0];
  if (c == 0x2018 || c == 0x2019 || c == 0xB4)
    return "'";
  if (c == 0x201C || c == 0x201D)
    return "\"";
  if (c == 0x2013 || c == 0x2014 || c == 0x2212)
    return "-";
  if (c == 0x152 || c == 0x153)
    return "oe";
  if (c == 0xA0)
    return " ";
  return "";
}

/* How two spellings of a card name are compared: lower-case ASCII, one space
 * between words, split cards as "a // b". */
static void fold_name(const char *name, char *out, size_t out_size)
{
  size_t used = 0;
  int space = 0;
  int slash = 0;
  while (name && *name) {
    char single[2];
    const char *text = plain(next_char(&name), single);
    for (; *text; ++text) {
      const char c = (char)SDL_tolower((unsigned char)*text);
      if (c == ' ' || c == '\t') {
        space = used > 0;
      } else if (c == '/') {
        slash = used > 0;
      } else if (used + 6 < out_size) {
        if (slash) {
          SDL_memcpy(out + used, " // ", 4);
          used += 4;
        } else if (space) {
          out[used++] = ' ';
        }
        space = slash = 0;
        out[used++] = c;
      }
    }
  }
  if (out_size)
    out[used] = '\0';
}

void shandalar_deck_clean_name(const char *title, char *out, size_t out_size)
{
  char ascii[160];
  size_t used = 0;
  int space = 0;
  while (title && *title) {
    char single[2];
    const char *text = plain(next_char(&title), single);
    if (*text == '/') {
      while (*title == '/')
        ++title;
      text = "-";
    } else if (*text == '&') {
      text = "and";
    }
    for (; *text; ++text) {
      if (*text == ' ' || *text == '\t') {
        space = used > 0;
      } else if (!SDL_strchr("<>:\"\\|?*;.", *text) && (unsigned char)*text >= 0x20 &&
                 used + 3 < sizeof(ascii)) {
        if (space)
          ascii[used++] = ' ';
        space = 0;
        ascii[used++] = *text;
      }
    }
  }
  if (used > SHANDALAR_DECK_NAME_LIMIT)
    used = SHANDALAR_DECK_NAME_LIMIT;
  while (used && (ascii[used - 1] == ' ' || ascii[used - 1] == '-'))
    --used;
  ascii[used] = '\0';
  SDL_strlcpy(out, used ? ascii : "Imported deck", out_size);
}

/* ------------------------------------------------------------ card index */

typedef struct Card {
  char *key;
  char *name;
  int id;
} Card;

struct ShandalarCardIndex {
  Card *by_name;
  int *by_id; /* positions in by_name, plus one */
  int count, capacity, id_capacity;
  int sorted;
};

ShandalarCardIndex *shandalar_card_index_create(void)
{
  return (ShandalarCardIndex *)SDL_calloc(1, sizeof(ShandalarCardIndex));
}

void shandalar_card_index_destroy(ShandalarCardIndex *index)
{
  int i;
  if (!index)
    return;
  for (i = 0; i < index->count; ++i) {
    SDL_free(index->by_name[i].key);
    SDL_free(index->by_name[i].name);
  }
  SDL_free(index->by_name);
  SDL_free(index->by_id);
  SDL_free(index);
}

void shandalar_card_index_add(ShandalarCardIndex *index, const char *name, int card_id)
{
  char key[160];
  char utf8[256];
  Card *card;
  if (!index || !name || !name[0] || card_id < 0 || card_id > 0xFFFFF)
    return;
  if (index->count == index->capacity) {
    const int capacity = index->capacity ? index->capacity * 2 : 4096;
    Card *cards = (Card *)SDL_realloc(index->by_name, capacity * sizeof(*cards));
    if (!cards)
      return;
    index->by_name = cards;
    index->capacity = capacity;
  }
  fold_name(name, key, sizeof(key));
  shandalar_deck_to_utf8(name, utf8, sizeof(utf8));
  card = &index->by_name[index->count];
  card->key = SDL_strdup(key);
  card->name = SDL_strdup(utf8);
  card->id = card_id;
  if (card->key && card->name)
    ++index->count;
  index->sorted = 0;
}

static int SDLCALL compare_cards(const void *a, const void *b)
{
  const Card *left = (const Card *)a, *right = (const Card *)b;
  const int order = SDL_strcmp(left->key, right->key);
  return order ? order : left->id - right->id;
}

static void sort_index(ShandalarCardIndex *index)
{
  int i, highest = 0;
  if (index->sorted)
    return;
  SDL_qsort(index->by_name, index->count, sizeof(*index->by_name), compare_cards);
  for (i = 0; i < index->count; ++i)
    highest = SDL_max(highest, index->by_name[i].id);
  SDL_free(index->by_id);
  index->by_id = (int *)SDL_calloc(highest + 1, sizeof(int));
  index->id_capacity = index->by_id ? highest + 1 : 0;
  for (i = 0; i < index->count && index->by_id; ++i)
    index->by_id[index->by_name[i].id] = i + 1;
  index->sorted = 1;
}

static int find_key(const ShandalarCardIndex *index, const char *key)
{
  int low = 0, high = index->count;
  while (low < high) {
    const int middle = (low + high) / 2;
    if (SDL_strcmp(index->by_name[middle].key, key) < 0)
      low = middle + 1;
    else
      high = middle;
  }
  return low < index->count && SDL_strcmp(index->by_name[low].key, key) == 0
             ? index->by_name[low].id : -1;
}

int shandalar_card_index_find(ShandalarCardIndex *index, const char *name)
{
  char key[160];
  char *split;
  int id;
  if (!index)
    return -1;
  sort_index(index);
  fold_name(name, key, sizeof(key));
  id = find_key(index, key);
  /* A split card is one physical card, so it has to match by its full name;
   * flip and double-faced cards are stored under their front face. */
  split = SDL_strstr(key, " // ");
  if (id < 0 && split) {
    *split = '\0';
    id = find_key(index, key);
  }
  return id;
}

const char *shandalar_card_index_name(ShandalarCardIndex *index, int card_id)
{
  if (!index)
    return NULL;
  sort_index(index);
  if (card_id < 0 || card_id >= index->id_capacity || !index->by_id[card_id])
    return NULL;
  return index->by_name[index->by_id[card_id] - 1].name;
}

/* --------------------------------------------------------------- reading */

void shandalar_deck_free(ShandalarDeck *deck)
{
  if (!deck)
    return;
  SDL_free(deck->entries);
  SDL_zerop(deck);
}

static void add_entry(ShandalarDeck *deck, const char *name, int count, int card_id,
                      int sideboard)
{
  ShandalarDeckEntry *entry;
  char utf8[128];
  int i;
  if (count <= 0 || !name)
    return;
  count = SDL_min(count, MAX_COUNT);
  shandalar_deck_to_utf8(name, utf8, sizeof(utf8));
  if (!utf8[0] && card_id < 0)
    return;
  for (i = 0; i < deck->entry_count; ++i) {
    entry = &deck->entries[i];
    if (entry->sideboard == sideboard && entry->card_id == card_id &&
        SDL_strcasecmp(entry->name, utf8) == 0) {
      entry->count = SDL_min(entry->count + count, MAX_COUNT);
      return;
    }
  }
  if (deck->entry_count == deck->entry_capacity) {
    const int capacity = deck->entry_capacity ? deck->entry_capacity * 2 : 64;
    ShandalarDeckEntry *entries;
    if (capacity > MAX_ENTRIES * 2)
      return;
    entries = (ShandalarDeckEntry *)SDL_realloc(deck->entries, capacity * sizeof(*entries));
    if (!entries)
      return;
    deck->entries = entries;
    deck->entry_capacity = capacity;
  }
  entry = &deck->entries[deck->entry_count++];
  SDL_strlcpy(entry->name, utf8, sizeof(entry->name));
  entry->count = count;
  entry->card_id = card_id;
  entry->sideboard = sideboard;
}

static char *trim(char *text)
{
  size_t length;
  while (*text == ' ' || *text == '\t')
    ++text;
  length = SDL_strlen(text);
  while (length && SDL_strchr(" \t\r", text[length - 1]))
    text[--length] = '\0';
  return text;
}

/* The next line of `*cursor`, trimmed; NULL at the end. */
static char *next_line(char **cursor)
{
  char *line = *cursor, *end;
  if (!line || !*line)
    return NULL;
  end = SDL_strchr(line, '\n');
  if (end) {
    *end = '\0';
    *cursor = end + 1;
  } else {
    *cursor = NULL;
  }
  return trim(line);
}

static int starts_with(const char *text, const char *prefix)
{
  return SDL_strncasecmp(text, prefix, SDL_strlen(prefix)) == 0;
}

/* -- XML: Cockatrice and Magic Online -- */

static void decode_entities(char *text)
{
  static const struct { const char *entity; char value; } kEntities[] = {
      {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
  char *out = text;
  while (*text) {
    size_t i;
    if (*text == '&' && text[1] == '#') {
      char *end;
      const Uint32 c = text[2] == 'x' ? (Uint32)SDL_strtoul(text + 3, &end, 16)
                                      : (Uint32)SDL_strtoul(text + 2, &end, 10);
      if (*end == ';' && c && c < 0x110000) {
        out += put_utf8(c, out);
        text = end + 1;
        continue;
      }
    }
    for (i = 0; i < SDL_arraysize(kEntities); ++i)
      if (starts_with(text, kEntities[i].entity))
        break;
    if (i < SDL_arraysize(kEntities)) {
      *out++ = kEntities[i].value;
      text += SDL_strlen(kEntities[i].entity);
    } else {
      *out++ = *text++;
    }
  }
  *out = '\0';
}

/* The value of attribute `name` in the tag from `tag` to `end`. */
static int attribute(const char *tag, const char *end, const char *name, char *out,
                     size_t out_size)
{
  const size_t length = SDL_strlen(name);
  const char *p = tag;
  while (p + length + 2 < end) {
    if (SDL_strchr(" \t\r\n", *p) && SDL_strncmp(p + 1, name, length) == 0 &&
        p[length + 1] == '=' && (p[length + 2] == '"' || p[length + 2] == '\'')) {
      const char *value = p + length + 3;
      const char *close = value;
      while (close < end && *close != p[length + 2])
        ++close;
      SDL_strlcpy(out, value, SDL_min(out_size, (size_t)(close - value) + 1));
      decode_entities(out);
      return 1;
    }
    ++p;
  }
  return 0;
}

static int read_xml(char *text, ShandalarDeck *deck)
{
  const int cockatrice = SDL_strstr(text, "<cockatrice_deck") != NULL;
  const char *tag = text;
  int zone = 0; /* 0 main, 1 sideboard, -1 not part of the deck */
  if (!cockatrice && !(SDL_strstr(text, "<Deck") && SDL_strstr(text, "<Cards ")))
    return 0;
  deck->format = cockatrice ? "Cockatrice" : "Magic Online";
  while ((tag = SDL_strchr(tag, '<')) != NULL) {
    const char *end = SDL_strchr(tag, '>');
    char name[128], value[32];
    if (!end)
      break;
    if (cockatrice && SDL_strncmp(tag, "<deckname>", 10) == 0) {
      const char *close = SDL_strchr(end + 1, '<');
      if (close) {
        SDL_strlcpy(deck->title, end + 1,
                    SDL_min(sizeof(deck->title), (size_t)(close - end)));
        decode_entities(deck->title);
      }
    } else if (cockatrice && SDL_strncmp(tag, "<zone ", 6) == 0) {
      if (attribute(tag, end, "name", value, sizeof(value)))
        zone = SDL_strcmp(value, "main") == 0 ? 0 : SDL_strcmp(value, "side") == 0 ? 1 : -1;
    } else if (cockatrice && SDL_strncmp(tag, "<card ", 6) == 0) {
      if (zone >= 0 && attribute(tag, end, "name", name, sizeof(name)))
        add_entry(deck, name,
                  attribute(tag, end, "number", value, sizeof(value)) ? SDL_atoi(value) : 1,
                  -1, zone);
    } else if (!cockatrice && SDL_strncmp(tag, "<Cards ", 7) == 0) {
      if (attribute(tag, end, "Name", name, sizeof(name))) {
        const int count = attribute(tag, end, "Quantity", value, sizeof(value))
                              ? SDL_atoi(value) : 1;
        const int side = attribute(tag, end, "Sideboard", value, sizeof(value)) &&
                         SDL_strcasecmp(value, "true") == 0;
        add_entry(deck, name, count, -1, side);
      }
    }
    tag = end + 1;
  }
  return deck->entry_count > 0;
}

/* -- Manalink -- */

static int read_manalink(char *text, ShandalarDeck *deck)
{
  char *line;
  int header = 0;
  deck->format = "Manalink";
  while ((line = next_line(&text)) != NULL) {
    if (line[0] == ';') {
      if (header == 0)
        shandalar_deck_to_utf8(line + 1, deck->title, sizeof(deck->title));
      else if (header == 1)
        shandalar_deck_to_utf8(line + 1, deck->description, sizeof(deck->description));
      else if (header == 7)
        shandalar_deck_to_utf8(line + 1, deck->comments, sizeof(deck->comments));
      ++header;
    } else if (line[0] == '.') {
      char *end;
      long id, count;
      /* ".vNone" and the like start the sideboards the gauntlet swaps in. */
      if (line[1] == 'v')
        break;
      id = SDL_strtol(line + 1, &end, 10);
      count = SDL_strtol(end, &end, 10);
      if (end != line + 1)
        add_entry(deck, trim(end), (int)count, (int)id, 0);
    }
  }
  return deck->entry_count > 0;
}

/* -- Text lists: Arena, MTGO, Magic Workstation, XMage, Forge -- */

/* Drop what follows a card's name: its set, number and finish. */
static void strip_suffixes(char *name)
{
  char *bar = SDL_strchr(name, '|');
  size_t length;
  char *open, *close;
  if (bar)
    *bar = '\0';
  trim(name);
  /* "*F*" and the like mark foils. */
  length = SDL_strlen(name);
  while (length > 3 && name[length - 1] == '*' && name[length - 3] == '*' &&
         name[length - 4] == ' ') {
    name[length - 4] = '\0';
    trim(name);
    length = SDL_strlen(name);
  }
  /* "(WAR) 208" */
  open = SDL_strrchr(name, '(');
  close = open ? SDL_strchr(open, ')') : NULL;
  if (open && close && open > name && open[-1] == ' ' && close - open >= 3 && close - open <= 7 &&
      (close[1] == '\0' || (close[1] == ' ' && !SDL_strchr(close + 2, ' ')))) {
    const char *c;
    for (c = open + 1; c < close; ++c)
      if (!SDL_isalnum((unsigned char)*c))
        return;
    *open = '\0';
  }
  /* Forge marks foils "Name+". */
  trim(name);
  length = SDL_strlen(name);
  if (length && name[length - 1] == '+')
    name[length - 1] = '\0';
}

enum { SECTION_MAIN, SECTION_SIDE, SECTION_SKIP };

/* A heading such as "Sideboard" or "Deck (60)": its section, or -1. */
static int heading(const char *line)
{
  static const struct { const char *word; int section; } kHeadings[] = {
      {"deck", SECTION_MAIN},       {"main", SECTION_MAIN},
      {"maindeck", SECTION_MAIN},   {"commander", SECTION_MAIN},
      {"sideboard", SECTION_SIDE},  {"companion", SECTION_SIDE},
      {"maybeboard", SECTION_SKIP}, {"tokens", SECTION_SKIP}};
  size_t i;
  for (i = 0; i < SDL_arraysize(kHeadings); ++i) {
    const size_t length = SDL_strlen(kHeadings[i].word);
    const char *rest = line + length;
    if (SDL_strncasecmp(line, kHeadings[i].word, length) != 0)
      continue;
    if (*rest == ':')
      ++rest;
    while (*rest == ' ')
      ++rest;
    if (*rest == '\0' || *rest == '(')
      return kHeadings[i].section;
  }
  return -1;
}

static int read_text(char *text, const char *file_name, int forge, ShandalarDeck *deck)
{
  char *line;
  int section = SECTION_MAIN;
  int about = 0;
  int marked = 0;            /* the list says where its sideboard is */
  int lines = 0, cards = 0;  /* to tell a deck from any other text file */
  int blocks = 0, in_block = 0;
  int first_total = 0, second_total = 0;
  int arena = 0, workstation = 0, xmage = 0;
  const char *extension = file_name ? SDL_strrchr(file_name, '.') : NULL;

  while ((line = next_line(&text)) != NULL) {
    int side = 0, count, found;
    char *end;
    if (!*line) {
      in_block = 0;
      continue;
    }
    if (forge) {
      if (line[0] == '[') {
        section = starts_with(line, "[main]") || starts_with(line, "[commander]") ? SECTION_MAIN
                  : starts_with(line, "[sideboard]") ? SECTION_SIDE : SECTION_SKIP;
        about = starts_with(line, "[metadata]");
        continue;
      }
      if (about && starts_with(line, "Name="))
        shandalar_deck_to_utf8(line + 5, deck->title, sizeof(deck->title));
      if (section == SECTION_SKIP)
        continue;
    }
    if (line[0] == '/' && line[1] == '/') {
      char *comment = trim(line + 2);
      if (starts_with(comment, "NAME")) {
        char *colon = SDL_strchr(comment, ':');
        if (colon)
          shandalar_deck_to_utf8(trim(colon + 1), deck->title, sizeof(deck->title));
      } else if (heading(comment) == SECTION_SIDE) {
        section = SECTION_SIDE;
        marked = 1;
      }
      continue;
    }
    if (line[0] == '#')
      continue;
    if (starts_with(line, "NAME:")) {
      shandalar_deck_to_utf8(trim(line + 5), deck->title, sizeof(deck->title));
      xmage = 1;
      continue;
    }
    if (starts_with(line, "LAYOUT "))
      continue;
    if (!forge) {
      if (SDL_strcasecmp(line, "About") == 0) {
        about = arena = 1;
        continue;
      }
      if (about && starts_with(line, "Name ")) {
        shandalar_deck_to_utf8(trim(line + 5), deck->title, sizeof(deck->title));
        about = 0;
        continue;
      }
      found = heading(line);
      if (found >= 0) {
        section = found;
        marked = 1;
        continue;
      }
    }
    if (starts_with(line, "SB:")) {
      line = trim(line + 3);
      side = marked = 1;
    }
    ++lines;
    count = (int)SDL_strtol(line, &end, 10);
    if (end == line || !SDL_isdigit((unsigned char)*line)) {
      if (!forge)
        continue;
      count = 1;
      end = line;
    } else {
      if (*end == 'x' || *end == 'X')
        ++end;
      if (*end != ' ' && *end != '\t')
        continue;
    }
    end = trim(end);
    if (*end == '[') {
      char *close = SDL_strchr(end, ']');
      if (!close)
        continue;
      if (memchr(end, ':', close - end))
        xmage = 1;
      else
        workstation = 1;
      end = trim(close + 1);
    }
    if (SDL_strstr(end, " (") && !forge)
      arena = 1;
    strip_suffixes(end);
    if (!*end)
      continue;
    ++cards;
    if (section == SECTION_SKIP)
      continue;
    if (!in_block) {
      ++blocks;
      in_block = 1;
    }
    if (blocks == 1)
      first_total += count;
    else
      second_total += count;
    /* A second block stays apart until it is known whether it is a sideboard. */
    add_entry(deck, end, count, -1, side || section == SECTION_SIDE ? 1 : blocks == 2 ? 2 : 0);
  }

  /* Without headings, some lists set the sideboard off with a blank line. */
  {
    const int blank_line_sideboard = !forge && !marked && blocks == 2 && second_total <= 15 &&
                                     (arena || first_total >= 40);
    int i, kept = 0;
    for (i = 0; i < deck->entry_count; ++i) {
      ShandalarDeckEntry entry = deck->entries[i];
      if (entry.sideboard == 2) {
        int j;
        entry.sideboard = blank_line_sideboard;
        for (j = 0; j < kept; ++j)
          if (deck->entries[j].sideboard == entry.sideboard &&
              SDL_strcasecmp(deck->entries[j].name, entry.name) == 0)
            break;
        if (j < kept) {
          deck->entries[j].count += entry.count;
          continue;
        }
      }
      deck->entries[kept++] = entry;
    }
    deck->entry_count = kept;
  }

  if (forge)
    deck->format = "Forge";
  else if (workstation || (extension && SDL_strcasecmp(extension, ".mwdeck") == 0))
    deck->format = "Magic Workstation";
  else if (xmage)
    deck->format = "XMage";
  else if (arena)
    deck->format = "MTG Arena text";
  else
    deck->format = "Text list";
  return deck->entry_count > 0 && cards * 2 >= lines;
}

/* A copy of the bytes as text, or NULL if they are not text. */
static char *as_text(const void *data, size_t size)
{
  const Uint8 *bytes = (const Uint8 *)data;
  char *text;
  if (size >= 2 && ((bytes[0] == 0xFF && bytes[1] == 0xFE) ||
                    (bytes[0] == 0xFE && bytes[1] == 0xFF))) {
    const int low = bytes[0] == 0xFF ? 0 : 1;
    size_t i, used = 0;
    text = (char *)SDL_malloc(size * 2 + 1);
    if (!text)
      return NULL;
    for (i = 2; i + 1 < size; i += 2) {
      const Uint32 c = bytes[i + low] | ((Uint32)bytes[i + 1 - low] << 8);
      used += put_utf8(c >= 0xD800 && c < 0xE000 ? '?' : c, text + used);
    }
    text[used] = '\0';
    return text;
  }
  if (size >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) {
    bytes += 3;
    size -= 3;
  }
  if (memchr(bytes, 0, size))
    return NULL;
  text = (char *)SDL_malloc(size + 1);
  if (text) {
    SDL_memcpy(text, bytes, size);
    text[size] = '\0';
  }
  return text;
}

/* Whether some line starts with `prefix`. */
static int has_line(const char *text, const char *prefix, int digit_after)
{
  const size_t length = SDL_strlen(prefix);
  while (text) {
    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n')
      ++text;
    if (SDL_strncasecmp(text, prefix, length) == 0 &&
        (!digit_after || SDL_isdigit((unsigned char)text[length])))
      return 1;
    text = SDL_strchr(text, '\n');
  }
  return 0;
}

int shandalar_deck_read(const void *data, size_t size, const char *file_name, ShandalarDeck *deck)
{
  char *text, *start;
  int ok;
  SDL_zerop(deck);
  if (!data || !size || size > 1024 * 1024 || !(text = as_text(data, size)))
    return 0;
  start = text;
  while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n')
    ++start;
  if (*start == '<')
    ok = read_xml(start, deck);
  else if (*start == ';' && has_line(start, ".", 1))
    ok = read_manalink(start, deck);
  else
    ok = read_text(start, file_name, has_line(start, "[main]", 0), deck);
  SDL_free(text);
  if (!ok)
    shandalar_deck_free(deck);
  return ok;
}

/* -------------------------------------------------------------- matching */

void shandalar_deck_match(ShandalarDeck *deck, ShandalarCardIndex *index)
{
  const int manalink = deck->format && SDL_strcmp(deck->format, "Manalink") == 0;
  int i, j, kept = 0;
  for (i = 0; i < deck->entry_count; ++i) {
    ShandalarDeckEntry entry = deck->entries[i];
    /* Manalink's own decks go by ID, as the game reads them; names in older
     * decks are not always spelled like the database's. */
    if (!manalink || !shandalar_card_index_name(index, entry.card_id))
      entry.card_id = shandalar_card_index_find(index, entry.name);
    for (j = 0; j < kept && entry.card_id >= 0; ++j)
      if (deck->entries[j].card_id == entry.card_id &&
          deck->entries[j].sideboard == entry.sideboard)
        break;
    if (entry.card_id >= 0 && j < kept)
      deck->entries[j].count = SDL_min(deck->entries[j].count + entry.count, MAX_COUNT);
    else
      deck->entries[kept++] = entry;
  }
  deck->entry_count = kept;
}

void shandalar_deck_totals(const ShandalarDeck *deck, int *found, int *missing)
{
  int i;
  *found = *missing = 0;
  for (i = 0; i < deck->entry_count; ++i)
    if (!deck->entries[i].sideboard)
      *(deck->entries[i].card_id >= 0 ? found : missing) += deck->entries[i].count;
}

/* --------------------------------------------------------------- writing */

char *shandalar_deck_write_dck(const ShandalarDeck *deck, ShandalarCardIndex *index,
                               const char *name, const char *description,
                               const char *date, const char *comments, size_t *size)
{
  const size_t capacity = 2048 + (size_t)deck->entry_count * 180;
  char *out = (char *)SDL_malloc(capacity);
  char description_bytes[20], comments_bytes[400];
  size_t used;
  int i;
  if (!out)
    return NULL;
  to_cp1252(description ? description : "", description_bytes, sizeof(description_bytes));
  to_cp1252(comments ? comments : "", comments_bytes, sizeof(comments_bytes));
  /* Name, description, author, email, date, revision, edition, comments. */
  used = (size_t)SDL_snprintf(out, capacity, ";%s\r\n;%s\r\n;\r\n;\r\n;%s\r\n;1\r\n;4th Edition\r\n;%s\r\n\r\n",
                              name, description_bytes, date ? date : "", comments_bytes);
  for (i = 0; i < deck->entry_count; ++i) {
    const ShandalarDeckEntry *entry = &deck->entries[i];
    const char *card;
    char bytes[160];
    if (entry->sideboard || entry->card_id < 0)
      continue;
    card = shandalar_card_index_name(index, entry->card_id);
    to_cp1252(card ? card : entry->name, bytes, sizeof(bytes));
    used += (size_t)SDL_snprintf(out + used, capacity - used, ".%d\t%d\t%s\r\n",
                                 entry->card_id, entry->count, bytes);
  }
  *size = used;
  return out;
}

char *shandalar_deck_write_text(const ShandalarDeck *deck, ShandalarCardIndex *index)
{
  const size_t capacity = 64 + (size_t)deck->entry_count * 160;
  char *out = (char *)SDL_malloc(capacity);
  size_t used = 0;
  int side, i;
  if (!out)
    return NULL;
  out[0] = '\0';
  for (side = 0; side < 2; ++side) {
    int first = 1;
    for (i = 0; i < deck->entry_count; ++i) {
      const ShandalarDeckEntry *entry = &deck->entries[i];
      const char *card;
      if (entry->sideboard != side)
        continue;
      card = shandalar_card_index_name(index, entry->card_id);
      if (side && first)
        used += (size_t)SDL_snprintf(out + used, capacity - used, "\nSideboard\n");
      first = 0;
      used += (size_t)SDL_snprintf(out + used, capacity - used, "%d %s\n", entry->count,
                                   card ? card : entry->name);
    }
  }
  return out;
}
