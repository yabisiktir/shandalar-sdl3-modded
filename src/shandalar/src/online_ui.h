#ifndef SHANDALAR_ONLINE_UI_H
#define SHANDALAR_ONLINE_UI_H

/* Play online: host a duel or join a friend's. Magic Duel only. */

#ifdef __cplusplus
extern "C" {
#endif

/* After the Settings screen is installed, whose overlay draws these. */
void shandalar_online_ui_install(void);

#ifdef __cplusplus
}

/* True while an Online screen covers the game. */
void shandalar_settings_ui_set_online(bool (*draw)(void));
#endif

#endif
