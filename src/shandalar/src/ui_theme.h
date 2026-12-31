#ifndef SHANDALAR_UI_THEME_H
#define SHANDALAR_UI_THEME_H

/* The look of the screens this project adds (Settings, My Decks). Colours,
 * fonts and every drawn surface live in ui_theme.cpp: a new skin, with
 * textures, changes that file and not the screens. */

#include <imgui.h>

namespace ui {

struct Colours {
  ImU32 backdrop;      /* dims the game behind a screen */
  ImU32 panel;         /* a screen's body */
  ImU32 panel_edge;
  ImU32 sidebar;       /* side columns and inset boxes */
  ImU32 selected;      /* the chosen row or tab */
  ImU32 hovered;
  ImU32 accent;        /* titles and the main button */
  ImU32 accent_bright; /* a held slider knob */
  ImU32 on_accent;     /* text on the accent */
  ImU32 text;
  ImU32 muted;
  ImU32 warning;
  ImU32 divider;
  ImU32 control;
  ImU32 control_hover;
  ImU32 on;
  ImU32 off;
};

extern const Colours colour;

struct Fonts {
  ImFont *title, *label, *help, *nav, *small;
};

extern Fonts font;

/* Touch-sized. */
const float kHeight = 56.0f;
const float kHeader = 84.0f;
const float kMargin = 16.0f;

void request_fonts(void);
void push(ImFont *font);

/* -- Surfaces -- */

/* A screen over the game: backdrop, panel, title. The header's right side and
 * the body are the caller's. End with end_screen(). */
struct Screen {
  ImVec2 min, max; /* the panel */
  ImDrawList *draw;
};
Screen begin_screen(const char *id, const char *title, bool focus);
void end_screen(void);
/* The darker column of a screen. */
void side_column(ImDrawList *draw, ImVec2 min, ImVec2 max, ImDrawFlags corners);
/* A raised or inset box: controls, cards, list selections. */
void surface(ImDrawList *draw, ImVec2 min, ImVec2 max, ImU32 fill, float rounding = 10.0f);
/* A box floating over another screen. */
void sheet(ImDrawList *draw, ImVec2 min, ImVec2 max);
/* A line across the content, with space around it. */
void divider(void);

/* -- Controls -- */

enum ButtonKind { kMain, kPlain, kQuiet };

/* A width of 0 fits the label. */
bool button(const char *label, float width = 0.0f, ButtonKind kind = kPlain,
            float height = kHeight);
bool toggle(const char *id, bool *on);
/* One of `count` labels; -1 selects none. A width of 0 fits the labels. */
bool segmented(const char *id, const char *const *labels, int count, int *selected,
               float width = 0.0f);
/* Drags the current window's content with a finger, and lets it glide. */
void finger_scroll(void);
/* A scrolling region that takes a finger. Always end with end_scroll(). */
void begin_scroll(const char *id, ImVec2 size, ImVec2 padding);
void end_scroll(void);
/* Text in the given font and colour, wrapped at the window's content edge. */
void text(ImFont *font, ImU32 color, const char *format, ...) IM_FMTARGS(3);

} // namespace ui

#endif
