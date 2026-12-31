#include "platform/deck_folder.h"
#include "platform/file_io.h"
#include "platform/legacy_io.h"
#include "platform/user_settings.h"

#include <SDL3/SDL.h>
#include <stdio.h>

#define CHECK(expr) do { if (!(expr)) { \
  fprintf(stderr, "Line %d: %s (%s)\n", __LINE__, #expr, SDL_GetError()); \
  return 1; } } while (0)

static int contains(const char *path, const char *expected)
{
  char text[64] = "";
  SDL_IOStream *io = shandalar_open_file_io(path, "rb");
  if (!io)
    return 0;
  text[SDL_ReadIO(io, text, sizeof(text) - 1)] = '\0';
  SDL_CloseIO(io);
  return SDL_strcmp(text, expected) == 0;
}

static int put(const char *path, const char *text)
{
  SDL_IOStream *io = shandalar_open_file_io(path, "wb");
  int ok;
  if (!io)
    return 0;
  ok = SDL_WriteIO(io, text, SDL_strlen(text)) == SDL_strlen(text);
  return SDL_CloseIO(io) && ok;
}

static int on_disk(const char *path)
{
  return SDL_GetPathInfo(path, NULL);
}

static int listed(const char *pattern)
{
  ShandalarFileList list;
  int count;
  if (!shandalar_list_files(pattern, &list))
    return -1;
  count = (int)list.count;
  shandalar_free_file_list(&list);
  return count;
}

static int run(const char *root)
{
  char user[1024], game[1024], deck[1100], copy[1100], out[1024];

  SDL_snprintf(user, sizeof(user), "%s/userdata", root);
  SDL_snprintf(game, sizeof(game), "%s/game/PlayDeck", root);
  CHECK(SDL_CreateDirectory(user) && SDL_CreateDirectory(game));
  CHECK(SDL_setenv_unsafe("SHANDALAR_USER_DATA_DIR", user, 1) == 0);
  CHECK(SDL_strstr(shandalar_deck_user_folder(), "userdata/PlayDeck"));

  SDL_snprintf(deck, sizeof(deck), "%s/Elves.dck", game);
  {
    SDL_IOStream *io = SDL_IOFromFile(deck, "wb");
    CHECK(io && SDL_WriteIO(io, "came with it", 12) == 12 && SDL_CloseIO(io));
  }
  CHECK(contains(deck, "came with it"));
  CHECK(!shandalar_deck_redirect(deck, 0, out, sizeof(out)));
  CHECK(!shandalar_deck_redirect("config.txt", 1, out, sizeof(out)));
  CHECK(!shandalar_deck_redirect("playdeck\\notes.txt", 1, out, sizeof(out)));

  /* By default a new deck, and a changed one that came with the game, are
   * written to the player's folder, and the original stays. */
  CHECK(!shandalar_deck_save_in_game());
  SDL_snprintf(copy, sizeof(copy), "%s/userdata/PlayDeck/Mine.dck", root);
  SDL_snprintf(deck, sizeof(deck), "%s\\Mine.dck", game);
  CHECK(put(deck, "mine"));
  CHECK(on_disk(copy) && contains(deck, "mine"));
  SDL_snprintf(deck, sizeof(deck), "%s/Elves.dck", game);
  CHECK(put(deck, "changed"));
  CHECK(contains(deck, "changed"));
  SDL_snprintf(copy, sizeof(copy), "%s/userdata/PlayDeck/Elves.dck", root);
  CHECK(on_disk(copy));
  CHECK(listed(game) >= 0);
  SDL_snprintf(out, sizeof(out), "%s/*.dck", game);
  CHECK(listed(out) == 2);
  /* The player's copy goes; the game's is there again. */
  CHECK(SDL_RemovePath(copy));
  CHECK(contains(deck, "came with it"));

  /* Saving in the game folder, but a deck already among the player's stays. */
  shandalar_user_setting_set("SaveDecksInGameFolder", "1");
  CHECK(shandalar_deck_save_in_game());
  SDL_snprintf(deck, sizeof(deck), "%s/Third.dck", game);
  CHECK(put(deck, "third"));
  CHECK(on_disk(deck));
  SDL_snprintf(deck, sizeof(deck), "%s/mine.DCK", game);
  CHECK(put(deck, "mine again"));
  CHECK(!on_disk(deck) && contains(deck, "mine again"));
  SDL_snprintf(out, sizeof(out), "%s/*.dck", game);
  CHECK(listed(out) == 3);
  /* Third went to the game folder and is still the player's. */
  CHECK(shandalar_deck_is_players("third") && shandalar_deck_is_players("Mine"));
  CHECK(!shandalar_deck_is_players("Elves") && !shandalar_deck_is_players("Thir"));
  shandalar_deck_note_saved_in_game("Third", 0);
  CHECK(!shandalar_deck_is_players("Third"));
  return 0;
}

int main(void)
{
  char root[1024];
  int failed;
  SDL_snprintf(root, sizeof(root), "%s/deck-folder-test-%llu", SDL_GetCurrentDirectory(),
               (unsigned long long)SDL_GetTicksNS());
  failed = !SDL_CreateDirectory(root) || run(root);
  if (!failed)
    puts("deck folder tests passed");
  return failed;
}
