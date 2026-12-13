#ifndef SHANDALAR_ANDROID_HOST_H
#define SHANDALAR_ANDROID_HOST_H

#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SDL_PollEvent with touches turned into the mouse input the games expect:
 * a tap clicks, holding a finger still right-clicks, moving it drags. */
bool shandalar_android_poll_event(SDL_Event *event);

/* The on-screen keyboard, keeping this part of the game's screen above it.
 * Text boxes drawn by ImGui ask for it themselves. */
void shandalar_android_show_keyboard(int x, int y, int width, int height);
void shandalar_android_hide_keyboard(void);

/* Choose a saved game in `folder` by extension, or name a new one. Waits for
 * the player; false if they cancel. */
bool shandalar_android_file_dialog(bool save, const char *folder, const char *extension,
                                   char *path, size_t path_size);

/* Magic Duel's World page. */
bool shandalar_android_start_adventure(void);

#ifdef __cplusplus
}
#endif

#endif
