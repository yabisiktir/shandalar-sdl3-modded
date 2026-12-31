#ifndef SHANDALAR_DECKS_UI_H
#define SHANDALAR_DECKS_UI_H

/* My Decks: import, export and tidy decks. Magic Duel only. */

#ifdef __cplusplus
extern "C" {
#endif

/* After the Settings screen is installed, which hosts these screens. */
void shandalar_decks_ui_install(void);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
/* What the Settings screen shows for the deck screens, when they are there. */
struct ShandalarDecksPanels {
  bool (*draw)(void);                /* true while a deck screen is up */
  void (*settings_page)(float width); /* Settings' "Decks" page */
};

void shandalar_settings_ui_set_decks(const ShandalarDecksPanels *panels);
#endif

#endif
