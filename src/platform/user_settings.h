#ifndef SHANDALAR_PLATFORM_USER_SETTINGS_H
#define SHANDALAR_PLATFORM_USER_SETTINGS_H

/* The player's own settings, chosen on the settings screen. They are kept
 * apart from the game's files, which an update may replace, as the same
 * "Key:value" lines as config.txt; they win over config.txt. */

#ifdef __cplusplus
extern "C" {
#endif

/* The value the player chose, or NULL. */
const char *shandalar_user_setting(const char *key);
int shandalar_user_setting_int(const char *key, int fallback);
/* NULL forgets the choice. Saved by shandalar_user_settings_save(). */
void shandalar_user_setting_set(const char *key, const char *value);
int shandalar_user_settings_save(void);

int shandalar_user_settings_count(void);
const char *shandalar_user_settings_key(int index);
const char *shandalar_user_settings_value(int index);

/* Where they are kept. */
const char *shandalar_user_settings_path(void);

#ifdef __cplusplus
}
#endif

#endif
