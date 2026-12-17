#include "platform/user_settings.h"

#include <SDL3/SDL.h>

#define MAX_SETTINGS 128

static struct {
  bool loaded;
  int count;
  char *keys[MAX_SETTINGS];
  char *values[MAX_SETTINGS];
} g_user;

const char *shandalar_user_settings_path(void)
{
  static char path[1024];
  if (!path[0]) {
    char *folder = SDL_GetPrefPath("Shandalar", "MagicDuel");
    if (!folder)
      return NULL;
    SDL_snprintf(path, sizeof(path), "%ssettings.txt", folder);
    SDL_free(folder);
  }
  return path;
}

static char *trimmed(const char *start, size_t length)
{
  while (length > 0 && SDL_isspace((unsigned char)*start)) {
    ++start;
    --length;
  }
  while (length > 0 && SDL_isspace((unsigned char)start[length - 1]))
    --length;
  return SDL_strndup(start, length);
}

static int find(const char *key)
{
  for (int i = 0; i < g_user.count; ++i)
    if (SDL_strcasecmp(g_user.keys[i], key) == 0)
      return i;
  return -1;
}

static void load(void)
{
  const char *path = shandalar_user_settings_path();
  char *text;
  if (g_user.loaded)
    return;
  g_user.loaded = true;
  text = path ? (char *)SDL_LoadFile(path, NULL) : NULL;
  if (!text)
    return;
  for (char *line = text; *line;) {
    char *end = SDL_strchr(line, '\n');
    const size_t length = end ? (size_t)(end - line) : SDL_strlen(line);
    const char *colon = NULL;
    for (size_t i = 0; i < length && !colon; ++i)
      if (line[i] == ':')
        colon = line + i;
    if (colon && line[0] != '/' && g_user.count < MAX_SETTINGS) {
      char *key = trimmed(line, (size_t)(colon - line));
      char *value = trimmed(colon + 1, length - (size_t)(colon + 1 - line));
      if (key && value && key[0] && find(key) < 0) {
        g_user.keys[g_user.count] = key;
        g_user.values[g_user.count++] = value;
      } else {
        SDL_free(key);
        SDL_free(value);
      }
    }
    line += length + (end ? 1 : 0);
  }
  SDL_free(text);
}

const char *shandalar_user_setting(const char *key)
{
  int index;
  load();
  index = find(key);
  return index < 0 ? NULL : g_user.values[index];
}

int shandalar_user_setting_int(const char *key, int fallback)
{
  const char *value = shandalar_user_setting(key);
  return value && value[0] ? SDL_atoi(value) : fallback;
}

void shandalar_user_setting_set(const char *key, const char *value)
{
  int index;
  load();
  index = find(key);
  if (index >= 0 && !value) {
    SDL_free(g_user.keys[index]);
    SDL_free(g_user.values[index]);
    --g_user.count;
    for (int i = index; i < g_user.count; ++i) {
      g_user.keys[i] = g_user.keys[i + 1];
      g_user.values[i] = g_user.values[i + 1];
    }
  } else if (index >= 0) {
    SDL_free(g_user.values[index]);
    g_user.values[index] = SDL_strdup(value);
  } else if (value && g_user.count < MAX_SETTINGS) {
    g_user.keys[g_user.count] = SDL_strdup(key);
    g_user.values[g_user.count++] = SDL_strdup(value);
  }
}

int shandalar_user_settings_save(void)
{
  const char *path = shandalar_user_settings_path();
  char temporary[1100];
  SDL_IOStream *file;
  bool ok;
  load();
  if (!path)
    return 0;
  SDL_snprintf(temporary, sizeof(temporary), "%s.new", path);
  file = SDL_IOFromFile(temporary, "wb");
  if (!file)
    return 0;
  ok = SDL_IOprintf(file, "// Chosen on the settings screen; these win over config.txt.\n") > 0;
  for (int i = 0; ok && i < g_user.count; ++i)
    ok = SDL_IOprintf(file, "%s:%s\n", g_user.keys[i], g_user.values[i]) > 0;
  ok = SDL_CloseIO(file) && ok;
  if (!ok || !SDL_RenamePath(temporary, path)) {
    SDL_RemovePath(temporary);
    return 0;
  }
  return 1;
}

int shandalar_user_settings_count(void)
{
  load();
  return g_user.count;
}

const char *shandalar_user_settings_key(int index)
{
  load();
  return index >= 0 && index < g_user.count ? g_user.keys[index] : NULL;
}

const char *shandalar_user_settings_value(int index)
{
  load();
  return index >= 0 && index < g_user.count ? g_user.values[index] : NULL;
}
