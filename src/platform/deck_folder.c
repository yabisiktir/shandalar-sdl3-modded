#include "platform/deck_folder.h"

#include "platform/file_io.h"
#include "platform/legacy_io.h"
#include "platform/user_settings.h"

#include <SDL3/SDL.h>

static const char kSetting[] = "SaveDecksInGameFolder";

const char *shandalar_deck_user_folder(void)
{
  static char folder[1024];
  if (!folder[0]) {
    const char *root = shandalar_user_data_root();
    if (root && SDL_strcmp(root, ".") != 0) {
      SDL_snprintf(folder, sizeof(folder), "%s/PlayDeck", root);
    } else {
      /* Without a user data folder of its own (Windows, or run by hand). */
      char *pref = SDL_GetPrefPath("Shandalar", "MagicDuel");
      if (!pref)
        return NULL;
      SDL_snprintf(folder, sizeof(folder), "%sPlayDeck", pref);
      SDL_free(pref);
    }
    for (char *c = folder; *c; ++c)
      if (*c == '\\')
        *c = '/';
  }
  return folder;
}

static int g_config_value = -1;

void shandalar_deck_reload_config(void)
{
  g_config_value = -1;
}

int shandalar_deck_save_in_game(void)
{
  const char *chosen = shandalar_user_setting(kSetting);
  if (chosen)
    return SDL_atoi(chosen) != 0;
  if (g_config_value < 0) {
    char line[400];
    SDL_IOStream *file = shandalar_open_file_io("config.txt", "r");
    g_config_value = 0;
    if (file) {
      while (shandalar_io_gets(line, sizeof(line), file))
        if (SDL_strncasecmp(line, kSetting, sizeof(kSetting) - 1) == 0 &&
            line[sizeof(kSetting) - 1] == ':')
          g_config_value = SDL_atoi(line + sizeof(kSetting)) != 0;
      shandalar_io_close(file);
    }
  }
  return g_config_value;
}

/* The last part of a "/" separated path. */
static const char *base_name(const char *path)
{
  const char *slash = SDL_strrchr(path, '/');
  return slash ? slash + 1 : path;
}

static int normalize(const char *path, char *out, size_t out_size)
{
  size_t length;
  if (!path || SDL_strlcpy(out, path, out_size) >= out_size)
    return 0;
  for (char *c = out; *c; ++c)
    if (*c == '\\')
      *c = '/';
  length = SDL_strlen(out);
  while (length > 1 && out[length - 1] == '/')
    out[--length] = '\0';
  return 1;
}

static int is_user_folder(const char *path)
{
  const char *folder = shandalar_deck_user_folder();
  const size_t length = folder ? SDL_strlen(folder) : 0;
  return length && SDL_strncmp(path, folder, length) == 0 &&
         (path[length] == '\0' || path[length] == '/');
}

int shandalar_deck_is_playdeck_folder(const char *directory)
{
  char path[1024];
  return normalize(directory, path, sizeof(path)) && !is_user_folder(path) &&
         SDL_strcasecmp(base_name(path), "PlayDeck") == 0;
}

typedef struct Search {
  const char *name;
  char found[260];
} Search;

static SDL_EnumerationResult SDLCALL find_name(void *context, const char *directory,
                                               const char *name)
{
  Search *search = (Search *)context;
  (void)directory;
  if (SDL_strcasecmp(name, search->name) != 0)
    return SDL_ENUM_CONTINUE;
  SDL_strlcpy(search->found, name, sizeof(search->found));
  return SDL_ENUM_SUCCESS;
}

static int game_folder_writable(const char *directory)
{
  char probe[1100];
  SDL_IOStream *io;
#ifndef _WIN32
  char resolved[1024];
  char absolute[2048];
  const char *found = directory;
  if (shandalar_resolve_existing_path(directory, resolved, sizeof(resolved)))
    found = shandalar_sdl_path(resolved, absolute, sizeof(absolute));
  SDL_snprintf(probe, sizeof(probe), "%s/.write-test", found);
#else
  SDL_snprintf(probe, sizeof(probe), "%s/.write-test", directory);
#endif
  io = SDL_IOFromFile(probe, "wb");
  if (!io)
    return 0;
  SDL_CloseIO(io);
  SDL_RemovePath(probe);
  return 1;
}

int shandalar_deck_redirect(const char *path, int for_write, char *out, size_t out_size)
{
  char normalized[1024];
  char parent[1024];
  const char *folder;
  const char *name;
  const char *dot;
  char *slash;
  Search search;

  if (!normalize(path, normalized, sizeof(normalized)) || is_user_folder(normalized))
    return 0;
  SDL_strlcpy(parent, normalized, sizeof(parent));
  slash = SDL_strrchr(parent, '/');
  if (!slash)
    return 0;
  *slash = '\0';
  if (SDL_strcasecmp(base_name(parent), "PlayDeck") != 0)
    return 0;
  name = base_name(normalized);
  dot = SDL_strrchr(name, '.');
  if (!dot || SDL_strcasecmp(dot, ".dck") != 0)
    return 0;
  folder = shandalar_deck_user_folder();
  if (!folder)
    return 0;

  search.name = name;
  search.found[0] = '\0';
  SDL_EnumerateDirectory(folder, find_name, &search);
  /* A deck stays where it is; a new or changed one goes where the player
   * chose. The game folder can be read-only (an AppImage), so writing there
   * falls back to the player's folder. */
  if (search.found[0]) {
    SDL_snprintf(out, out_size, "%s/%s", folder, search.found);
    return 1;
  }
  if (!for_write)
    return 0;
  if (shandalar_deck_save_in_game() && game_folder_writable(parent)) {
    char deck[260];
    SDL_strlcpy(deck, name, sizeof(deck));
    deck[SDL_strlen(deck) - 4] = '\0';
    shandalar_deck_note_saved_in_game(deck, 1);
    return 0;
  }
  SDL_CreateDirectory(folder);
  SDL_snprintf(out, out_size, "%s/%s", folder, name);
  return 1;
}

/* The names of the decks saved in the game folder, which otherwise look like
 * the ones that came with the game. */
static const char kSaved[] = "saved-in-game.txt";

static char *read_saved(void)
{
  char path[1100];
  const char *folder = shandalar_deck_user_folder();
  if (!folder)
    return NULL;
  SDL_snprintf(path, sizeof(path), "%s/%s", folder, kSaved);
  return (char *)SDL_LoadFile(path, NULL);
}

void shandalar_deck_each_saved_in_game(void (*found)(const char *name, void *context),
                                       void *context)
{
  char *text = read_saved();
  char *line = text;
  while (line && *line) {
    char *end = SDL_strchr(line, '\n');
    if (end)
      *end = '\0';
    if (*line)
      found(line, context);
    line = end ? end + 1 : NULL;
  }
  SDL_free(text);
}

typedef struct Names {
  const char *except;
  char *text;
  size_t used, size;
  int listed;
} Names;

static void keep_others(const char *name, void *context)
{
  Names *names = (Names *)context;
  const size_t length = SDL_strlen(name);
  if (SDL_strcasecmp(name, names->except) == 0) {
    names->listed = 1;
  } else if (names->used + length + 2 < names->size) {
    SDL_memcpy(names->text + names->used, name, length);
    names->used += length;
    names->text[names->used++] = '\n';
  }
}

void shandalar_deck_note_saved_in_game(const char *name, int saved)
{
  const char *folder = shandalar_deck_user_folder();
  char path[1100];
  Names names;
  SDL_zero(names);
  names.except = name;
  names.size = 64 * 1024;
  names.text = (char *)SDL_malloc(names.size);
  if (!folder || !names.text) {
    SDL_free(names.text);
    return;
  }
  shandalar_deck_each_saved_in_game(keep_others, &names);
  if (names.listed != (saved != 0)) {
    if (saved && names.used + SDL_strlen(name) + 2 < names.size)
      names.used += (size_t)SDL_snprintf(names.text + names.used, names.size - names.used,
                                         "%s\n", name);
    SDL_CreateDirectory(folder);
    SDL_snprintf(path, sizeof(path), "%s/%s", folder, kSaved);
    SDL_SaveFile(path, names.text, names.used);
    shandalar_user_data_sync();
  }
  SDL_free(names.text);
}

/* "\nname\n...", lower-case. */
typedef struct Blob {
  char *text;
  size_t used, size;
} Blob;

static void add_name(Blob *blob, const char *name, size_t length)
{
  size_t i;
  if (blob->used + length + 3 > blob->size) {
    const size_t size = (blob->size + length) * 2 + 1024;
    char *text = (char *)SDL_realloc(blob->text, size);
    if (!text)
      return;
    blob->text = text;
    blob->size = size;
  }
  if (!blob->used)
    blob->text[blob->used++] = '\n';
  for (i = 0; i < length; ++i)
    blob->text[blob->used++] = (char)SDL_tolower((unsigned char)name[i]);
  blob->text[blob->used++] = '\n';
  blob->text[blob->used] = '\0';
}

static SDL_EnumerationResult SDLCALL add_file(void *context, const char *directory,
                                              const char *name)
{
  const char *dot = SDL_strrchr(name, '.');
  (void)directory;
  if (dot && SDL_strcasecmp(dot, ".dck") == 0)
    add_name((Blob *)context, name, (size_t)(dot - name));
  return SDL_ENUM_CONTINUE;
}

static void add_saved(const char *name, void *context)
{
  add_name((Blob *)context, name, SDL_strlen(name));
}

int shandalar_deck_is_players(const char *name)
{
  static Blob blob;
  static SDL_Time folder_time, saved_time;
  static Uint64 saved_size;
  static int read;
  const char *folder = shandalar_deck_user_folder();
  char path[1100];
  char wanted[300];
  SDL_PathInfo info;
  SDL_Time folder_now = 0, saved_now = 0;
  Uint64 size_now = 0;
  size_t i;

  if (!folder)
    return 0;
  if (SDL_GetPathInfo(folder, &info))
    folder_now = info.modify_time;
  SDL_snprintf(path, sizeof(path), "%s/%s", folder, kSaved);
  if (SDL_GetPathInfo(path, &info)) {
    saved_now = info.modify_time;
    size_now = info.size;
  }
  if (!read || folder_now != folder_time || saved_now != saved_time || size_now != saved_size) {
    blob.used = 0;
    if (blob.text)
      blob.text[0] = '\0';
    SDL_EnumerateDirectory(folder, add_file, &blob);
    shandalar_deck_each_saved_in_game(add_saved, &blob);
    folder_time = folder_now;
    saved_time = saved_now;
    saved_size = size_now;
    read = 1;
  }
  SDL_snprintf(wanted, sizeof(wanted), "\n%s\n", name);
  for (i = 0; wanted[i]; ++i)
    wanted[i] = (char)SDL_tolower((unsigned char)wanted[i]);
  return blob.used && SDL_strstr(blob.text, wanted) != NULL;
}

static ShandalarDeckScreens g_screens;
static char g_edit_next[64];

void shandalar_deck_set_screens(ShandalarDeckScreens screens)
{
  g_screens = screens;
}

ShandalarDeckScreens shandalar_deck_screens(void)
{
  return g_screens;
}

void shandalar_deck_edit_next(const char *name)
{
  SDL_strlcpy(g_edit_next, name ? name : "", sizeof(g_edit_next));
}

int shandalar_deck_take_edit_next(char *name, size_t name_size)
{
  if (!g_edit_next[0])
    return 0;
  SDL_strlcpy(name, g_edit_next, name_size);
  g_edit_next[0] = '\0';
  return 1;
}
