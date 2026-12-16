#ifndef SHANDALAR_MOBILE_HOST_H
#define SHANDALAR_MOBILE_HOST_H

#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SDL_PollEvent with touches turned into the mouse input the games expect:
 * a tap clicks, holding a finger still right-clicks, moving it drags. */
bool shandalar_mobile_poll_event(SDL_Event *event);

/* The adventure's own screens, without windows: there, holding a finger down
 * holds the left button (to keep walking). Its menu has a button. */
void shandalar_mobile_set_adventure_input(bool adventure);

/* The on-screen keyboard, keeping this part of the game's screen above it.
 * Text boxes drawn by ImGui ask for it themselves. */
void shandalar_mobile_show_keyboard(int x, int y, int width, int height);
void shandalar_mobile_hide_keyboard(void);

/* Choose a saved game in `folder` by extension, or name a new one. Waits for
 * the player; false if they cancel. */
bool shandalar_mobile_file_dialog(bool save, const char *folder, const char *extension,
                                   char *path, size_t path_size);

/* Choose one of `items`, one per line, from a list with a search box. Waits
 * for the player; -1 if they cancel. */
int shandalar_mobile_choose_item(const char *items, int current);

/* The game's window exists; iOS adds the zoom then. */
void shandalar_mobile_window_ready(SDL_Window *window);

/* Magic Duel's World page. */
bool shandalar_mobile_start_adventure(void);

#ifdef __cplusplus
}
#endif

#endif
