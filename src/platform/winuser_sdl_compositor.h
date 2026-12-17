#ifndef SHANDALAR_WINUSER_SDL_COMPOSITOR_H
#define SHANDALAR_WINUSER_SDL_COMPOSITOR_H

#include "platform/winuser_compat.h"

typedef struct SDL_Renderer SDL_Renderer;
typedef struct SDL_Texture SDL_Texture;
typedef union SDL_Event SDL_Event;

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*ShandalarWin32WindowTextureVisitor)(HWND window,
                                                   SDL_Texture *texture,
                                                   const RECT *window_rect,
                                                   int texture_width,
                                                   int texture_height,
                                                   void *userdata);

int shandalar_win32_sdl_compositor_init(SDL_Renderer *renderer);
int shandalar_win32_sdl_compositor_process_event(SDL_Renderer *renderer,
                                                  const SDL_Event *event);
void shandalar_win32_sdl_compositor_update(void);
void shandalar_win32_sdl_compositor_present(SDL_Renderer *renderer);
void shandalar_win32_sdl_compositor_visit_all(
    ShandalarWin32WindowTextureVisitor visitor, void *userdata);
void shandalar_win32_sdl_compositor_visit_subtree(
    HWND root, ShandalarWin32WindowTextureVisitor visitor, void *userdata);
SDL_Texture *shandalar_win32_sdl_compositor_texture(HWND window,
                                                     int *width,
                                                     int *height);
SDL_Texture *shandalar_win32_sdl_compositor_control_texture(HWND window,
                                                             int *width,
                                                             int *height);
void shandalar_win32_sdl_compositor_forget_window(HWND window);
int shandalar_win32_is_builtin_control(HWND window);
void shandalar_win32_sdl_compositor_shutdown(void);
/* How the game's pictures are stretched to the screen. */
SDL_ScaleMode shandalar_win32_picture_scale_mode(void);
/* While set, the game gets no mouse or touch input. */
void shandalar_win32_set_overlay_input(int owns_input);

/* ---- Fingers (Android) ---- Points are on the virtual screen. */

typedef enum TouchDragKind {
  TOUCH_DRAG_BUTTON, /* drags like the left button */
  TOUCH_DRAG_SCROLL, /* scrolls; follow with scroll_by */
  TOUCH_DRAG_HOVER   /* only moves the pointer, e.g. to look through a hand */
} TouchDragKind;

/* What a finger that went down at (x, y) and has since moved by (dx, dy) does. */
TouchDragKind shandalar_win32_touch_drag_kind(float x, float y, float dx, float dy);
/* Scrolls the window the last TOUCH_DRAG_SCROLL was for. 0 at its end. */
int shandalar_win32_touch_scroll_by(float dx, float dy);
/* Moves a tap that just missed a small control onto it. */
void shandalar_win32_touch_snap(float *x, float *y);

/* Asks a window how many pixels one step of its scroll bar is. */
#define WM_SHANDALAR_QUERY_SCROLL_STEP 0x8444

#ifdef __cplusplus
}
#endif

#endif
