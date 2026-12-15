#ifndef SHANDALAR_WINUSER_IMGUI_BRIDGE_H
#define SHANDALAR_WINUSER_IMGUI_BRIDGE_H

#include "platform/winuser_compat.h"

typedef struct SDL_Renderer SDL_Renderer;
typedef struct SDL_Window SDL_Window;
typedef union SDL_Event SDL_Event;

#ifdef __cplusplus
extern "C" {
#endif

/* Called after ImGui::NewFrame() and before ImGui::Render(). */
int shandalar_win32_imgui_init(SDL_Window *window, SDL_Renderer *renderer);
int shandalar_win32_imgui_process_event(SDL_Renderer *renderer, const SDL_Event *event);
void shandalar_win32_imgui_begin_frame(void);
void shandalar_win32_imgui_begin_logical_frame(int width, int height);
void shandalar_win32_imgui_present(SDL_Renderer *renderer);
void shandalar_win32_imgui_render(SDL_Renderer *renderer);
void shandalar_win32_imgui_shutdown(void);
void shandalar_win32_imgui_set_menu_sprite(const void *encoded_sprite,
                                            const unsigned char *palette_bgra);
void shandalar_win32_imgui_register_territory_menu(HWND territory);
void shandalar_win32_imgui_unregister_territory_menu(HWND territory);
/* Draw standard controls (buttons, check boxes, edits, combo boxes, list
 * boxes, up-down) as classic Windows controls, colored through the parent's
 * WM_CTLCOLOR* replies, instead of ImGui widgets. Off by default. */
void shandalar_win32_imgui_set_classic_controls(int enabled);
/* Nonzero while a combo box's drop-down list was open in the last frame:
 * Enter then closes the list rather than pressing the dialog's default
 * button. */
int shandalar_win32_imgui_combo_list_open(void);

#ifdef __cplusplus
}
#endif

#endif
