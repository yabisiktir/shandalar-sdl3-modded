#include "platform/deck_folder.h"
#include "platform/winuser_imgui_bridge.h"

#include "platform/gdi_compat.h"
#include "platform/winuser_compat.h"
#include "platform/winuser_sdl_compositor.h"
#include "facemaker/src/facemaker_types.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <imgui_internal.h>

#include <cctype>
#include <vector>
#include <climits>

#ifndef _WIN32
extern "C" int shandalar_resolve_existing_path(const char *path, char *out, size_t out_size);
#endif
#ifdef SHANDALAR_MOBILE
#include <string>
extern "C" int shandalar_mobile_choose_item(const char *items, int current);
extern "C" void shandalar_report_by_player(void);
#endif

namespace {

SDL_Renderer *g_renderer;
struct DialogFont {
  const char *face;
  int pixel_size;
  const char *file;
  ImFont *font;
};
DialogFont g_dialog_fonts[] = {
    {"Benguiat Bk BT", 13, "TT0127M_.TTF", nullptr},
    {"Benguiat Bk BT", 16, "TT0127M_.TTF", nullptr},
    {"Benguiat Bk BT", 19, "TT0127M_.TTF", nullptr},
    {"Benguiat Bk BT", 23, "TT0127M_.TTF", nullptr},
    {"Benguiat Bk BT", 30, "TT0127M_.TTF", nullptr},
    {"Trebuchet MS", 12, "TT0298M_.TTF", nullptr},
    {"MS Sans Serif", 15, "TT0298M_.TTF", nullptr},
};
/* Faces and sizes outside the table above (e.g. Magic.exe's shell, whose
 * sizes follow the window height): added to the atlas on first use, ready
 * from the next frame. */
struct CachedFont {
  const char *file;
  int pixel_size;
  ImFont *font;
};
std::vector<CachedFont> g_cached_fonts;
std::vector<CachedFont> g_pending_fonts;
HWND g_territory_menu_windows[2];
/* Set by the host: a screen drawn over the game, and what a menu's
 * "Settings..." opens. */
void (*g_overlay_draw)(void);
void (*g_settings_action)(void);
HWND g_listbox_drag_candidate;
bool g_combo_list_open; /* set while drawing a frame with an open drop-down */
HWND g_listbox_drag_target;
/* This cache is an adventure asset and survives duel ImGui contexts. */
ImU32 g_shared_menu_sprite_pixels[64 * 64];
int g_shared_menu_sprite_width;
int g_shared_menu_sprite_height;

bool is_builtin_control(HWND window)
{
  return shandalar_win32_is_builtin_control(window) != 0;
}

bool is_descendant_or_self(HWND window, HWND ancestor)
{
  while (window) {
    if (window == ancestor)
      return true;
    window = GetParent(window);
  }
  return false;
}

bool is_dialog_control(HWND window)
{
  char class_name[32] = {};
  for (window = GetParent(window); window; window = GetParent(window)) {
    GetClassNameA(window, class_name, sizeof(class_name));
    if (SDL_strcasecmp(class_name, "#32770") == 0)
      return true;
  }
  return false;
}

void strip_mnemonic_markers(char *text)
{
  size_t source = 0;
  size_t destination = 0;
  while (text[source]) {
    if (text[source] == '&') {
      if (text[source + 1] == '&') {
        text[destination++] = '&';
        source += 2;
      } else {
        ++source;
      }
    } else {
      text[destination++] = text[source++];
    }
  }
  text[destination] = '\0';
}

/* A popup's parent is its owner, which does not clip it: the deck builder
 * opened from a small dialog fills the screen. */
bool push_popup_clip_rect(HWND window, ImDrawList *draw_list)
{
  if ((GetWindowLongA(window, GWL_STYLE) & WS_POPUP) != WS_POPUP &&
      !(GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_SHANDALAR_UNCLIPPED))
    return false;
  draw_list->PushClipRectFullScreen();
  return true;
}

bool push_child_clip_rect(HWND window, ImDrawList *draw_list)
{
  RECT client = {};
  POINT top_left = {};
  POINT bottom_right = {};
  if (!GetClientRect(window, &client))
    return false;
  top_left.x = client.left;
  top_left.y = client.top;
  bottom_right.x = client.right;
  bottom_right.y = client.bottom;
  if (!ClientToScreen(window, &top_left) ||
      !ClientToScreen(window, &bottom_right))
    return false;
  draw_list->PushClipRect(ImVec2(static_cast<float>(top_left.x),
                                 static_cast<float>(top_left.y)),
                          ImVec2(static_cast<float>(bottom_right.x),
                                 static_cast<float>(bottom_right.y)), true);
  return true;
}

void draw_window_tree(SDL_Renderer *renderer, HWND window, ImDrawList *draw_list)
{
  if (!IsWindowVisible(window))
    return;

  RECT rect = {};
  GetWindowRect(window, &rect);
  const int width = rect.right - rect.left;
  const int height = rect.bottom - rect.top;
  if (!is_builtin_control(window) && width > 0 && height > 0) {
    int texture_width = 0;
    int texture_height = 0;
    SDL_Texture *texture =
        shandalar_win32_sdl_compositor_texture(window, &texture_width,
                                                &texture_height);
    if (texture) {
      if (shandalar_win32_should_render_caption(window)) {
        int caption_height = GetSystemMetrics(SM_CYCAPTION);
        draw_list->AddImage(reinterpret_cast<ImTextureID>(texture),
                            ImVec2(static_cast<float>(rect.left),
                                   static_cast<float>(rect.top + caption_height)),
                            ImVec2(static_cast<float>(rect.right), static_cast<float>(rect.bottom)),
                            ImVec2(0.0f, 0.0f),
                            ImVec2(1.0f, static_cast<float>(texture_height - caption_height) /
                                            texture_height));
      } else {
        draw_list->AddImage(reinterpret_cast<ImTextureID>(texture),
                            ImVec2(static_cast<float>(rect.left), static_cast<float>(rect.top)),
                            ImVec2(static_cast<float>(rect.right), static_cast<float>(rect.bottom)));
      }
    }
  }

  HWND child = shandalar_win32_linked_window(window, GW_CHILD);
  if (child)
    child = shandalar_win32_linked_window(child, GW_HWNDLAST);
  const bool clipped = child && push_child_clip_rect(window, draw_list);
  for (; child; child = shandalar_win32_linked_window(child, GW_HWNDPREV)) {
    const bool popup = push_popup_clip_rect(child, draw_list);
    draw_window_tree(renderer, child, draw_list);
    if (popup)
      draw_list->PopClipRect();
  }
  if (clipped)
    draw_list->PopClipRect();
}

void send_control_command(HWND window, int notification)
{
  HWND parent = GetParent(window);
  if (parent)
    PostMessageA(parent, WM_COMMAND,
                 MAKEWPARAM(GetDlgCtrlID(window), notification), (LPARAM)window);
}

/* An up-down control's click: the parent hears of it (WM_NOTIFY,
 * UDN_DELTAPOS) before the position and the buddy's text change. */
void step_updown(HWND window, HWND buddy, int position, int delta)
{
  HWND parent = GetParent(window);
  int next = position;
  if (delta > 0 && next < INT_MAX) ++next;
  if (delta < 0 && next > INT_MIN) --next;
  if (parent) {
    struct {
      struct {
        HWND hwndFrom;
        UINT_PTR idFrom;
        UINT code;
      } hdr;
      int iPos;
      int iDelta;
    } notify = {{window, static_cast<UINT_PTR>(GetDlgCtrlID(window)),
                 static_cast<UINT>(-722) /* UDN_DELTAPOS */},
                position, delta};
    SendMessageA(parent, WM_NOTIFY, static_cast<WPARAM>(GetDlgCtrlID(window)),
                 reinterpret_cast<LPARAM>(&notify));
  }
  next = static_cast<int>(SendMessageA(window, UDM_SETPOS32, 0, next));
  if (buddy) {
    SetFocus(buddy);
    if (next != position)
      send_control_command(buddy, EN_CHANGE);
  }
}

void draw_window_scrollbars(HWND window)
{
  RECT client = {};
  POINT origin = {};
  const LONG style = GetWindowLongA(window, GWL_STYLE);
  int minimum;
  int maximum;
  int position;
  const float horizontal_extent =
      static_cast<float>(GetSystemMetrics(SM_CYHSCROLL));
  const float vertical_extent =
      static_cast<float>(GetSystemMetrics(SM_CXVSCROLL));
  if (!GetClientRect(window, &client) || !ClientToScreen(window, &origin))
    return;

  ImGui::PushID(window);
#ifdef SHANDALAR_MOBILE
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                      ImVec2(4.0f, (horizontal_extent - ImGui::GetFontSize()) * 0.5f));
  ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 48.0f);
#endif
  if ((style & WS_HSCROLL) &&
      GetScrollRange(window, SB_HORZ, &minimum, &maximum) && maximum > minimum) {
    position = GetScrollPos(window, SB_HORZ);
    ImGui::SetCursorScreenPos(
        ImVec2(static_cast<float>(origin.x),
               static_cast<float>(origin.y + client.bottom)));
    if (ImGui::ArrowButton("##scroll-left", ImGuiDir_Left))
      SendMessageA(window, WM_HSCROLL, SB_LINELEFT, 0);
    ImGui::SameLine(0.0f, 0.0f);
    ImGui::SetNextItemWidth(static_cast<float>(client.right) -
                            horizontal_extent * 2.0f);
    if (ImGui::SliderInt("##hscroll-position", &position, minimum, maximum, "",
                         ImGuiSliderFlags_AlwaysClamp))
      SendMessageA(window, WM_HSCROLL,
                   MAKEWPARAM(SB_THUMBPOSITION, position), 0);
    ImGui::SameLine(0.0f, 0.0f);
    if (ImGui::ArrowButton("##scroll-right", ImGuiDir_Right))
      SendMessageA(window, WM_HSCROLL, SB_LINERIGHT, 0);
  }

  if ((style & WS_VSCROLL) &&
      GetScrollRange(window, SB_VERT, &minimum, &maximum) && maximum > minimum) {
    const float slider_height =
        static_cast<float>(client.bottom) - vertical_extent * 2.0f;
    /* ImGui vertical sliders put their minimum at the bottom, opposite to a
     * Win32 scrollbar.  Mirror the display value in both directions so the
     * Win32 minimum remains at the top. */
    position = maximum - (GetScrollPos(window, SB_VERT) - minimum);
    ImGui::SetCursorScreenPos(
        ImVec2(static_cast<float>(origin.x + client.right),
               static_cast<float>(origin.y)));
    if (ImGui::ArrowButton("##scroll-up", ImGuiDir_Up))
      SendMessageA(window, WM_VSCROLL, SB_LINEUP, 0);
    ImGui::SetCursorScreenPos(
        ImVec2(static_cast<float>(origin.x + client.right),
               static_cast<float>(origin.y) + vertical_extent));
    if (ImGui::VSliderInt("##vscroll-position",
                          ImVec2(vertical_extent, slider_height), &position,
                          minimum, maximum, "",
                          ImGuiSliderFlags_AlwaysClamp))
      SendMessageA(window, WM_VSCROLL,
                   MAKEWPARAM(SB_THUMBPOSITION,
                              maximum - (position - minimum)), 0);
    ImGui::SetCursorScreenPos(
        ImVec2(static_cast<float>(origin.x + client.right),
               static_cast<float>(origin.y + client.bottom) - vertical_extent));
    if (ImGui::ArrowButton("##scroll-down", ImGuiDir_Down))
      SendMessageA(window, WM_VSCROLL, SB_LINEDOWN, 0);
  }
#ifdef SHANDALAR_MOBILE
  ImGui::PopStyleVar(2);
#endif
  ImGui::PopID();
}

void draw_static_text(const char *text, const RECT &rect, LONG style,
                      ImU32 color)
{
  constexpr LONG static_type_mask = 0x1fL;
  constexpr LONG static_center = 0x01L;
  constexpr LONG static_right = 0x02L;
  constexpr LONG static_simple = 0x0bL;
  constexpr LONG static_left_no_word_wrap = 0x0cL;
  const LONG type = style & static_type_mask;
  const float left = static_cast<float>(rect.left);
  const float top = static_cast<float>(rect.top);
  const float right = static_cast<float>(rect.right);
  const float bottom = static_cast<float>(rect.bottom);
  const float width = right - left;
  const float line_height = ImGui::GetTextLineHeight();
  ImDrawList *draw_list = ImGui::GetWindowDrawList();
  const char *cursor = text;
  float y = top;

  draw_list->PushClipRect(ImVec2(left, top), ImVec2(right, bottom), true);
  while (*cursor && y < bottom) {
    const char *line_start = cursor;
    const char *line_end = cursor;
    const char *last_space = nullptr;

    while (*line_end && *line_end != '\n') {
      const char *candidate_end = line_end + 1;
      if (type != static_simple && type != static_left_no_word_wrap &&
          ImGui::CalcTextSize(line_start, candidate_end).x > width) {
        if (last_space && last_space > line_start)
          line_end = last_space;
        else if (line_end == line_start)
          line_end = candidate_end;
        break;
      }
      if (std::isspace(static_cast<unsigned char>(*line_end)))
        last_space = line_end;
      line_end = candidate_end;
    }

    const char *visible_end = line_end;
    while (visible_end > line_start &&
           std::isspace(static_cast<unsigned char>(visible_end[-1])))
      --visible_end;
    const float line_width = ImGui::CalcTextSize(line_start, visible_end).x;
    float x = left;
    if (type == static_center)
      x += (width - line_width) * 0.5f;
    else if (type == static_right)
      x += width - line_width;
    draw_list->AddText(ImVec2(x, y), color, line_start, visible_end);
    y += line_height;

    cursor = line_end;
    if (*cursor == '\n')
      ++cursor;
    else
      while (*cursor && std::isspace(static_cast<unsigned char>(*cursor)))
        ++cursor;
    if (type == static_simple || type == static_left_no_word_wrap)
      break;
  }
  draw_list->PopClipRect();
}

#ifdef SHANDALAR_MOBILE
const char *const kMenuFont = "TT0298M_.TTF";
const int kMenuFontSize = 24;
#endif

/* Null until the next frame the first time it is asked for. */
ImFont *cached_font(const char *file, int size)
{
  for (const CachedFont &cached : g_cached_fonts)
    if (cached.pixel_size == size && SDL_strcasecmp(cached.file, file) == 0)
      return cached.font;
  for (const CachedFont &pending : g_pending_fonts)
    if (pending.pixel_size == size && SDL_strcasecmp(pending.file, file) == 0)
      return nullptr;
  g_pending_fonts.push_back({file, size, nullptr});
  return nullptr;
}

ImFont *dialog_control_font(HWND window)
{
  LOGFONTA description = {};
  HFONT font = reinterpret_cast<HFONT>(SendMessageA(window, WM_GETFONT, 0, 0));
  if (!font || GetObjectA(font, sizeof(description), &description) != sizeof(description))
    return nullptr;
  const int size = description.lfHeight < 0 ? -description.lfHeight
                                             : description.lfHeight;
  for (const DialogFont &candidate : g_dialog_fonts)
    if (candidate.font && candidate.pixel_size == size &&
        SDL_strcasecmp(candidate.face, description.lfFaceName) == 0)
      return candidate.font;
  if (size <= 0 || size > 96)
    return nullptr;
  const bool bold = description.lfWeight >= FW_BOLD;
  const char *file = shandalar_font_file_for_face(description.lfFaceName, bold,
                                                  description.lfItalic);
  /* The condensed sans has a separate bold file; ImGui cannot embolden. */
  if (bold && SDL_strcasecmp(file, "TT0298M_.TTF") == 0)
    file = "TT0300M_.TTF";
  return cached_font(file, size);
}

/* ImGui opens the file itself, so find its spelling on case-sensitive disks. */
void resolve_font_path(char *path, size_t size)
{
#ifndef _WIN32
  char resolved[1024];
  if (shandalar_resolve_existing_path(path, resolved, sizeof(resolved)))
    SDL_strlcpy(path, resolved, size);
#else
  (void)path;
  (void)size;
#endif
}

/* Screen pixels per pixel of the game's own size. Fonts are rasterized at
 * that density, so their text is as sharp as the screen allows instead of
 * being stretched from the game's size. */
float g_font_density = 1.0f;

void measure_font_density(SDL_Renderer *renderer)
{
  int output_w = 0, output_h = 0, logical_w = 0, logical_h = 0;
  const char *setting = SDL_getenv("SHANDALAR_FONT_DENSITY");
  g_font_density = 1.0f;
  if (setting && *setting) {
    g_font_density = SDL_clamp((float)SDL_atof(setting), 1.0f, 4.0f);
    return;
  }
  if (SDL_GetCurrentRenderOutputSize(renderer, &output_w, &output_h) &&
      SDL_GetRenderLogicalPresentation(renderer, &logical_w, &logical_h, nullptr) &&
      logical_w > 0 && logical_h > 0)
    g_font_density = SDL_clamp(SDL_min((float)output_w / logical_w, (float)output_h / logical_h),
                               1.0f, 4.0f);
}

ImFontConfig font_config()
{
  ImFontConfig config;
  config.RasterizerDensity = g_font_density;
  /* Latin-1, and the bullet that marks the player's own decks. */
  static const ImWchar ranges[] = {0x20, 0xFF, 0x2022, 0x2022, 0};
  config.GlyphRanges = ranges;
  return config;
}

/* Between frames only: the atlas cannot change while a frame is built. */
void load_pending_fonts()
{
  if (g_pending_fonts.empty())
    return;
  ImGuiIO &io = ImGui::GetIO();
  const char *font_root = shandalar_default_font_root();
  for (CachedFont &pending : g_pending_fonts) {
    if (font_root && *font_root) {
      char path[1024];
      SDL_snprintf(path, sizeof(path), "%s/%s", font_root, pending.file);
      resolve_font_path(path, sizeof(path));
      const ImFontConfig config = font_config();
      pending.font = io.Fonts->AddFontFromFileTTF(
          path, static_cast<float>(pending.pixel_size), &config);
    }
    g_cached_fonts.push_back(pending);
  }
  g_pending_fonts.clear();
  io.Fonts->Build();
  ImGui_ImplSDLRenderer3_DestroyFontsTexture();
}

ImU32 legacy_static_text_color(HWND window)
{
  HDC dc = shandalar_window_backing_dc(window);
  HWND parent = GetParent(window);
  COLORREF color;
  if (!dc)
    return ImGui::GetColorU32(ImGuiCol_Text);
  if (parent)
    SendMessageA(parent, WM_CTLCOLORSTATIC, (WPARAM)dc, (LPARAM)window);
  color = shandalar_dc_resolve_color(dc, GetTextColor(dc));
  return IM_COL32(color & 0xff, (color >> 8) & 0xff,
                  (color >> 16) & 0xff, 255);
}

void draw_owner_draw_button(HWND window, const RECT &rect,
                            float width, float height)
{
  DRAWITEMSTRUCT item = {};
  HDC dc;
  HWND parent;
  SDL_Texture *texture;
  bool clicked = ImGui::InvisibleButton("##owner-draw", ImVec2(width, height));

  item.CtlType = ODT_BUTTON;
  item.CtlID = static_cast<UINT>(GetDlgCtrlID(window));
  item.itemState = (ImGui::IsItemActive() ? ODS_SELECTED : 0) |
                   (GetFocus() == window ? ODS_FOCUS : 0);
  item.hwndItem = window;
  item.rcItem.right = static_cast<LONG>(width);
  item.rcItem.bottom = static_cast<LONG>(height);
  dc = shandalar_window_backing_dc(window);
  parent = GetParent(window);
  item.hDC = dc;
  if (dc && parent) {
    SendMessageA(parent, WM_DRAWITEM, item.CtlID, (LPARAM)&item);
    shandalar_window_content_changed(window);
  }
  texture = shandalar_win32_sdl_compositor_control_texture(window, nullptr,
                                                            nullptr);
  if (texture) {
    ImGui::GetWindowDrawList()->AddImage(
        reinterpret_cast<ImTextureID>(texture),
        ImVec2(static_cast<float>(rect.left), static_cast<float>(rect.top)),
        ImVec2(static_cast<float>(rect.right), static_cast<float>(rect.bottom)));
  }
  if (clicked) {
    SetFocus(window);
    send_control_command(window, BN_CLICKED);
  }
}

HWND static_click_proxy(HWND window)
{
  int target_id;
  switch (GetDlgCtrlID(window)) {
  case 1126: target_id = 1120; break;
  case 1127: target_id = 1122; break;
  case 1128: target_id = 1124; break;
  case 1129: target_id = 1123; break;
  case 1130: target_id = 1121; break;
  case 1131: target_id = 1125; break;
  default: return nullptr;
  }
  return GetDlgItem(GetParent(window), target_id);
}

bool draw_coin_flip_title(HWND window, const char *text, const RECT &rect)
{
  if (GetDlgCtrlID(window) != 0x41b)
    return false;

  HWND parent = GetParent(window);
  char parent_class[32] = {};
  RECT parent_rect = {};
  if (!parent ||
      !GetClassNameA(parent, parent_class, sizeof(parent_class)) ||
      SDL_strcasecmp(parent_class, "#32770") != 0 ||
      !GetWindowRect(parent, &parent_rect))
    return false;

  const ImVec2 text_size = ImGui::CalcTextSize(text);
  const float x = (static_cast<float>(parent_rect.left + parent_rect.right) -
                   text_size.x) * 0.5f;
  const float y = static_cast<float>(rect.top);
  ImDrawList *draw_list = ImGui::GetWindowDrawList();
  draw_list->AddRectFilled(ImVec2(x - 10.0f, y - 3.0f),
                           ImVec2(x + text_size.x + 10.0f,
                                  y + text_size.y + 3.0f),
                           IM_COL32(48, 32, 80, 255));
  draw_list->AddText(ImVec2(x + 1.0f, y), IM_COL32_WHITE, text);
  draw_list->AddText(ImVec2(x, y), IM_COL32_WHITE, text);
  return true;
}

/* ---- Classic (Windows 95) controls ---------------------------------------
 * Magic.exe's shell colors its controls through WM_CTLCOLOR* and expects the
 * system's 3D look. These draw that look with ImGui primitives and keep
 * ImGui only for input. */
bool g_classic_controls;

const ImU32 kClassicFace = IM_COL32(192, 192, 192, 255);
const ImU32 kClassicLight = IM_COL32(223, 223, 223, 255);
const ImU32 kClassicHighlight = IM_COL32(255, 255, 255, 255);
const ImU32 kClassicShadow = IM_COL32(128, 128, 128, 255);
const ImU32 kClassicDarkShadow = IM_COL32(0, 0, 0, 255);
const ImU32 kClassicSelection = IM_COL32(0, 0, 128, 255);
const ImU32 kClassicWhite = IM_COL32(255, 255, 255, 255);
const ImU32 kClassicBlack = IM_COL32(0, 0, 0, 255);

ImU32 colorref_to_imu32(COLORREF color)
{
  return IM_COL32(color & 0xff, (color >> 8) & 0xff, (color >> 16) & 0xff, 255);
}

COLORREF imu32_to_colorref(ImU32 color)
{
  return RGB((color >> IM_COL32_R_SHIFT) & 0xff, (color >> IM_COL32_G_SHIFT) & 0xff,
             (color >> IM_COL32_B_SHIFT) & 0xff);
}

struct ClassicColors {
  ImU32 text;
  ImU32 background;
  bool has_background;
};

/* Ask the parent for a control's colors the way Windows does; unhandled
 * replies (0) keep the system defaults. */
ClassicColors classic_ctl_colors(HWND window, UINT message, ImU32 default_text,
                                 ImU32 default_background, bool default_has_background)
{
  ClassicColors colors = {default_text, default_background, default_has_background};
  HDC dc = shandalar_window_backing_dc(window);
  HWND parent = GetParent(window);
  if (!dc || !parent)
    return colors;
  SetTextColor(dc, imu32_to_colorref(default_text));
  LRESULT brush = SendMessageA(parent, message, (WPARAM)dc, (LPARAM)window);
  if (!brush)
    return colors;
  colors.text = colorref_to_imu32(shandalar_dc_resolve_color(dc, GetTextColor(dc)));
  COLORREF brush_color;
  if (shandalar_brush_color((HGDIOBJ)brush, &brush_color)) {
    colors.background = colorref_to_imu32(shandalar_dc_resolve_color(dc, brush_color));
    colors.has_background = true;
  } else {
    colors.has_background = false;
  }
  return colors;
}

void classic_fill(ImDrawList *draw_list, float left, float top, float right, float bottom,
                  ImU32 color)
{
  if (right > left && bottom > top)
    draw_list->AddRectFilled(ImVec2(left, top), ImVec2(right, bottom), color);
}

/* One-pixel frame: top/left in one color, bottom/right in another. */
void classic_frame(ImDrawList *draw_list, float left, float top, float right, float bottom,
                   ImU32 top_left, ImU32 bottom_right)
{
  classic_fill(draw_list, left, top, right - 1.0f, top + 1.0f, top_left);
  classic_fill(draw_list, left, top, left + 1.0f, bottom - 1.0f, top_left);
  classic_fill(draw_list, left, bottom - 1.0f, right, bottom, bottom_right);
  classic_fill(draw_list, right - 1.0f, top, right, bottom, bottom_right);
}

void classic_raised(ImDrawList *draw_list, float left, float top, float right, float bottom)
{
  classic_frame(draw_list, left, top, right, bottom, kClassicLight, kClassicDarkShadow);
  classic_frame(draw_list, left + 1.0f, top + 1.0f, right - 1.0f, bottom - 1.0f,
                kClassicHighlight, kClassicShadow);
}

void classic_sunken(ImDrawList *draw_list, float left, float top, float right, float bottom)
{
  classic_frame(draw_list, left, top, right, bottom, kClassicShadow, kClassicHighlight);
  classic_frame(draw_list, left + 1.0f, top + 1.0f, right - 1.0f, bottom - 1.0f,
                kClassicDarkShadow, kClassicLight);
}

/* Face for push buttons, the combo drop button and up-down arrows. */
void classic_button_face(ImDrawList *draw_list, float left, float top, float right,
                         float bottom, bool pressed)
{
  classic_fill(draw_list, left, top, right, bottom, kClassicFace);
  if (pressed) {
    classic_frame(draw_list, left, top, right, bottom, kClassicDarkShadow, kClassicDarkShadow);
    classic_frame(draw_list, left + 1.0f, top + 1.0f, right - 1.0f, bottom - 1.0f,
                  kClassicShadow, kClassicShadow);
  } else {
    classic_raised(draw_list, left, top, right, bottom);
  }
}

void classic_arrow(ImDrawList *draw_list, float center_x, float center_y, float size, bool up,
                   ImU32 color)
{
  const float half = size;
  const float rise = size * 0.5f;
  if (up)
    draw_list->AddTriangleFilled(ImVec2(center_x - half, center_y + rise * 0.5f),
                                 ImVec2(center_x + half, center_y + rise * 0.5f),
                                 ImVec2(center_x, center_y - rise), color);
  else
    draw_list->AddTriangleFilled(ImVec2(center_x - half, center_y - rise * 0.5f),
                                 ImVec2(center_x + half, center_y - rise * 0.5f),
                                 ImVec2(center_x, center_y + rise), color);
}

/* Disabled text is embossed: white below right, gray on top. */
void classic_text(ImDrawList *draw_list, ImVec2 position, ImU32 color, bool enabled,
                  const char *text)
{
  if (!text || !*text)
    return;
  if (!enabled) {
    draw_list->AddText(ImVec2(position.x + 1.0f, position.y + 1.0f), kClassicHighlight, text);
    color = kClassicShadow;
  }
  draw_list->AddText(position, color, text);
}


/* Underline the access key ("&Ante" -> A) of a single line drawn at
 * position; text is the control's raw window text. */
void classic_mnemonic(ImDrawList *draw_list, HWND window, ImVec2 position, ImU32 color)
{
  char raw[1024] = {};
  char before[1024] = {};
  size_t used = 0;
  GetWindowTextA(window, raw, sizeof(raw));
  for (const char *p = raw; *p && used + 1 < sizeof(before); ++p) {
    if (*p != '&') {
      before[used++] = *p;
      continue;
    }
    if (p[1] == '&') {
      before[used++] = '&';
      ++p;
      continue;
    }
    if (!p[1] || p[1] == '\n')
      return;
    before[used] = '\0';
    const float x = position.x + ImGui::CalcTextSize(before).x;
    const float width = ImGui::CalcTextSize(p + 1, p + 2).x;
    const float y = position.y + ImGui::GetFontSize() - 1.0f;
    draw_list->AddRectFilled(ImVec2(x, y), ImVec2(x + width, y + 1.0f), color);
    return;
  }
}

/* The dotted focus rectangle. */
void classic_focus_rect(ImDrawList *draw_list, float left, float top, float right, float bottom)
{
  const ImU32 color = kClassicBlack;
  for (float x = left; x < right; x += 2.0f) {
    draw_list->AddRectFilled(ImVec2(x, top), ImVec2(x + 1.0f, top + 1.0f), color);
    draw_list->AddRectFilled(ImVec2(x, bottom - 1.0f), ImVec2(x + 1.0f, bottom), color);
  }
  for (float y = top; y < bottom; y += 2.0f) {
    draw_list->AddRectFilled(ImVec2(left, y), ImVec2(left + 1.0f, y + 1.0f), color);
    draw_list->AddRectFilled(ImVec2(right - 1.0f, y), ImVec2(right, y + 1.0f), color);
  }
}

const float kClassicGlyph = 13.0f;

void classic_check_glyph(ImDrawList *draw_list, float left, float top, bool checked,
                         bool enabled)
{
  const float right = left + kClassicGlyph;
  const float bottom = top + kClassicGlyph;
  classic_sunken(draw_list, left, top, right, bottom);
  classic_fill(draw_list, left + 2.0f, top + 2.0f, right - 2.0f, bottom - 2.0f,
               enabled ? kClassicWhite : kClassicFace);
  if (checked) {
    const ImU32 mark = enabled ? kClassicBlack : kClassicShadow;
    const ImVec2 points[] = {ImVec2(left + 3.5f, top + 6.5f), ImVec2(left + 5.5f, top + 8.5f),
                             ImVec2(left + 9.5f, top + 4.5f)};
    draw_list->AddPolyline(points, 3, mark, ImDrawFlags_None, 2.0f);
  }
}

void classic_radio_glyph(ImDrawList *draw_list, float left, float top, bool checked,
                         bool enabled)
{
  const ImVec2 center(left + kClassicGlyph * 0.5f, top + kClassicGlyph * 0.5f);
  const float pi = 3.14159265f;
  draw_list->AddCircleFilled(center, 5.5f, enabled ? kClassicWhite : kClassicFace, 20);
  /* Outer ring: shadow on the upper left, highlight on the lower right;
   * inner ring: dark shadow and light. */
  draw_list->PathArcTo(center, 6.0f, pi * 0.75f, pi * 1.75f, 12);
  draw_list->PathStroke(kClassicShadow, ImDrawFlags_None, 1.0f);
  draw_list->PathArcTo(center, 6.0f, pi * 1.75f, pi * 2.75f, 12);
  draw_list->PathStroke(kClassicHighlight, ImDrawFlags_None, 1.0f);
  draw_list->PathArcTo(center, 5.0f, pi * 0.75f, pi * 1.75f, 12);
  draw_list->PathStroke(kClassicDarkShadow, ImDrawFlags_None, 1.0f);
  draw_list->PathArcTo(center, 5.0f, pi * 1.75f, pi * 2.75f, 12);
  draw_list->PathStroke(kClassicLight, ImDrawFlags_None, 1.0f);
  if (checked)
    draw_list->AddCircleFilled(center, 2.0f, enabled ? kClassicBlack : kClassicShadow, 12);
}

bool draw_classic_button(HWND window, const char *text, const RECT &rect, LONG style,
                         bool enabled)
{
  const LONG type = style & BS_TYPEMASK;
  if (type == BS_OWNERDRAW)
    return false;
  ImDrawList *draw_list = ImGui::GetWindowDrawList();
  const float left = static_cast<float>(rect.left);
  const float top = static_cast<float>(rect.top);
  const float right = static_cast<float>(rect.right);
  const float bottom = static_cast<float>(rect.bottom);
  const float width = right - left;
  const float height = bottom - top;
  const ImVec2 text_size = ImGui::CalcTextSize(text);

  if (type == BS_GROUPBOX) {
    ClassicColors colors = classic_ctl_colors(window, WM_CTLCOLORSTATIC, kClassicBlack,
                                              kClassicFace, false);
    const float line_y = top + ImGui::GetTextLineHeight() * 0.5f;
    const float label_x = left + 8.0f;
    const float label_right = text[0] ? label_x + text_size.x + 4.0f : label_x;
    /* Etched frame: shadow line with a highlight line inside it. */
    for (int pass = 0; pass < 2; ++pass) {
      const float o = static_cast<float>(pass);
      const ImU32 color = pass ? kClassicHighlight : kClassicShadow;
      classic_fill(draw_list, left + o, line_y + o, label_x - 2.0f, line_y + o + 1.0f, color);
      classic_fill(draw_list, label_right, line_y + o, right - 1.0f - (1 - o), line_y + o + 1.0f,
                   color);
      classic_fill(draw_list, left + o, line_y + o, left + o + 1.0f, bottom - 1.0f - (1 - o), color);
      classic_fill(draw_list, left + o, bottom - 2.0f + o, right - (1 - o), bottom - 1.0f + o,
                   color);
      classic_fill(draw_list, right - 2.0f + o, line_y + o, right - 1.0f + o, bottom - (1 - o),
                   color);
    }
    if (text[0]) {
      if (colors.has_background)
        classic_fill(draw_list, label_x - 2.0f, top, label_right, top + text_size.y,
                     colors.background);
      classic_text(draw_list, ImVec2(label_x, top), colors.text, enabled, text);
      classic_mnemonic(draw_list, window, ImVec2(label_x, top),
                       enabled ? colors.text : kClassicShadow);
    }
    return true;
  }

  const bool is_check = type == BS_CHECKBOX || type == BS_AUTOCHECKBOX;
  const bool is_radio = type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON;
  const bool clicked = ImGui::InvisibleButton("##classic-button", ImVec2(width, height));
  const bool pressed = ImGui::IsItemActive() && ImGui::IsItemHovered();

  if (is_check || is_radio) {
    ClassicColors colors = classic_ctl_colors(window, WM_CTLCOLORSTATIC, kClassicBlack,
                                              kClassicFace, false);
    const bool checked = SendMessageA(window, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const bool left_text = (style & BS_LEFTTEXT) != 0;
    const float glyph_left = left_text ? right - kClassicGlyph : left;
    const float glyph_top = top + (height - kClassicGlyph) * 0.5f;
    const float text_x = left_text ? left : left + kClassicGlyph + 4.0f;
    if (colors.has_background)
      classic_fill(draw_list, left, top, right, bottom, colors.background);
    if (is_check)
      classic_check_glyph(draw_list, glyph_left, glyph_top, checked, enabled && !pressed);
    else
      classic_radio_glyph(draw_list, glyph_left, glyph_top, checked, enabled && !pressed);
    draw_list->PushClipRect(ImVec2(left, top), ImVec2(right, bottom), true);
    const ImVec2 text_pos(text_x, top + (height - text_size.y) * 0.5f);
    classic_text(draw_list, text_pos, colors.text, enabled, text);
    classic_mnemonic(draw_list, window, text_pos, enabled ? colors.text : kClassicShadow);
    if (GetFocus() == window && text[0])
      classic_focus_rect(draw_list, text_pos.x - 1.0f, text_pos.y - 1.0f,
                         SDL_min(right, text_pos.x + text_size.x + 1.0f),
                         text_pos.y + text_size.y + 1.0f);
    draw_list->PopClipRect();
    if (clicked && enabled) {
      SetFocus(window);
      SendMessageA(window, BM_CLICK, 0, 0);
    }
    return true;
  }

  /* Push buttons; the default one has an extra black frame. */
  float face_left = left, face_top = top, face_right = right, face_bottom = bottom;
  if (type == BS_DEFPUSHBUTTON) {
    classic_frame(draw_list, left, top, right, bottom, kClassicDarkShadow, kClassicDarkShadow);
    face_left += 1.0f;
    face_top += 1.0f;
    face_right -= 1.0f;
    face_bottom -= 1.0f;
  }
  classic_button_face(draw_list, face_left, face_top, face_right, face_bottom, pressed);
  const float shift = pressed ? 1.0f : 0.0f;
  draw_list->PushClipRect(ImVec2(left, top), ImVec2(right, bottom), true);
  const ImVec2 text_pos(left + (width - text_size.x) * 0.5f + shift,
                        top + (height - text_size.y) * 0.5f + shift);
  classic_text(draw_list, text_pos, kClassicBlack, enabled, text);
  classic_mnemonic(draw_list, window, text_pos, enabled ? kClassicBlack : kClassicShadow);
  if (GetFocus() == window)
    classic_focus_rect(draw_list, face_left + 4.0f, face_top + 4.0f, face_right - 4.0f,
                       face_bottom - 4.0f);
  draw_list->PopClipRect();
  if (clicked && enabled) {
    SetFocus(window);
    send_control_command(window, BN_CLICKED);
  }
  return true;
}

bool draw_classic_edit(HWND window, char *text, size_t text_size, const RECT &rect, LONG style,
                       bool enabled)
{
  ImDrawList *draw_list = ImGui::GetWindowDrawList();
  const float left = static_cast<float>(rect.left);
  const float top = static_cast<float>(rect.top);
  const float right = static_cast<float>(rect.right);
  const float bottom = static_cast<float>(rect.bottom);
  const bool read_only = (style & ES_READONLY) != 0;
  ClassicColors colors = classic_ctl_colors(
      window, (read_only || !enabled) ? WM_CTLCOLORSTATIC : WM_CTLCOLOREDIT, kClassicBlack,
      (read_only || !enabled) ? kClassicFace : kClassicWhite, true);
  const bool bordered = (style & WS_BORDER) != 0;
  const float inset = bordered ? 2.0f : 0.0f;
  if (bordered)
    classic_sunken(draw_list, left, top, right, bottom);
  if (colors.has_background)
    classic_fill(draw_list, left + inset, top + inset, right - inset, bottom - inset,
                 colors.background);

  ImGuiInputTextFlags flags = 0;
  if (read_only) flags |= ImGuiInputTextFlags_ReadOnly;
  HWND next_control = GetWindow(window, GW_HWNDPREV);
  char next_class[32] = {};
  if (next_control && GetClassNameA(next_control, next_class, sizeof(next_class)) &&
      SDL_strcasecmp(next_class, "msctls_updown32") == 0)
    flags |= ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_CharsNoBlank;
  const float inner_height = bottom - top - inset * 2.0f;
  float padding_y = (inner_height - ImGui::GetTextLineHeight()) * 0.5f;
  if (padding_y < 0.0f || (style & ES_MULTILINE)) padding_y = 0.0f;
  ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_Text, enabled ? colors.text : kClassicShadow);
  ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, kClassicSelection);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2.0f, padding_y));
  ImGui::SetCursorScreenPos(ImVec2(left + inset, top + inset));
  bool changed;
  if (style & ES_MULTILINE) {
    changed = ImGui::InputTextMultiline("##edit", text, text_size,
                                        ImVec2(right - left - inset * 2.0f, inner_height), flags);
  } else {
    ImGui::SetNextItemWidth(right - left - inset * 2.0f);
    changed = ImGui::InputText("##edit", text, text_size, flags);
  }
  ImGui::PopStyleVar(3);
  ImGui::PopStyleColor(5);
  if (ImGui::IsItemFocused()) SetFocus(window);
  /* ImGui hands its text back when an edit closes. By then the dialog may
   * have replaced an invalid entry in EN_KILLFOCUS; keep that. */
  if (changed && GetFocus() == window) {
    SetWindowTextA(window, text);
    send_control_command(window, EN_CHANGE);
  }
  return true;
}


#ifdef SHANDALAR_MOBILE
const float kClassicScrollbar = 28.0f;
const float kListRowPadding = 18.0f;
const float kComboGrow = 8.0f;
#else
const float kClassicScrollbar = 16.0f;
const float kListRowPadding = 2.0f;
const float kComboGrow = 0.0f;
#endif
const float kComboRowPadding = 8.0f; /* easier to hit than Windows' 2 */

/* Lets a finger scroll the current ImGui window, which keeps gliding when let
 * go. True while a release must not choose the item below it. */
bool touch_scroll()
{
#ifdef SHANDALAR_MOBILE
  static ImGuiID target;
  static bool dragging;
  static float velocity;
  const ImGuiIO &io = ImGui::GetIO();
  const ImGuiID id = ImGui::GetID("##touch-scroll");
  if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
      ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
      io.MousePos.x < ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - kClassicScrollbar) {
    target = id;
    dragging = false;
    velocity = 0.0f;
  }
  if (target != id)
    return false;
  if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
    dragging = dragging || ImGui::IsMouseDragging(ImGuiMouseButton_Left);
    if (dragging && io.DeltaTime > 0.0f) {
      ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
      velocity += (-io.MouseDelta.y / io.DeltaTime - velocity) * 0.4f;
    }
    return dragging;
  }
  if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    return dragging;
  if (!dragging || SDL_fabsf(velocity) < 20.0f) {
    target = 0;
    return false;
  }
  ImGui::SetScrollY(ImGui::GetScrollY() + velocity * io.DeltaTime);
  velocity *= SDL_expf(-3.0f * io.DeltaTime);
#endif
  return false;
}

/* Typing a letter in a list or combo box selects the next item that starts
 * with it, wrapping around, as on Windows. -1 when nothing was typed. */
int keyboard_list_letter_target(HWND window, int current, int count)
{
  const ImVector<ImWchar> &typed = ImGui::GetIO().InputQueueCharacters;
  char class_name[32] = {};
  GetClassNameA(window, class_name, sizeof(class_name));
  const bool combo = SDL_strcasecmp(class_name, "COMBOBOX") == 0;
  int found = -1;
  for (int t = 0; t < typed.Size; ++t) {
    const ImWchar ch = typed[t];
    if (ch <= ' ' || ch >= 0x80)
      continue;
    const int start = found >= 0 ? found : current;
    for (int step = 1; step <= count; ++step) {
      const int i = ((start < 0 ? -1 : start) + step) % count;
      char item[1024] = {};
      SendMessageA(window, combo ? CB_GETLBTEXT : LB_GETTEXT, i, (LPARAM)item);
      if (SDL_tolower((unsigned char)item[0]) == SDL_tolower(ch)) {
        found = i;
        break;
      }
    }
  }
  return found == current ? -1 : found;
}

/* The selection a key moves a list or combo box to, as on Windows: arrows,
 * Page Up/Down (by `page` rows), Home and End. -1 when no key moves it. Only
 * the control with the focus listens. */
int keyboard_list_target(HWND window, int current, int count, int page)
{
  if (count <= 0 || GetFocus() != window)
    return -1;
  int next;
  if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
    next = current < 0 ? 0 : current + 1;
  else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
    next = current < 0 ? 0 : current - 1;
  else if (ImGui::IsKeyPressed(ImGuiKey_PageDown))
    next = (current < 0 ? 0 : current) + SDL_max(1, page);
  else if (ImGui::IsKeyPressed(ImGuiKey_PageUp))
    next = (current < 0 ? 0 : current) - SDL_max(1, page);
  else if (ImGui::IsKeyPressed(ImGuiKey_Home, false))
    next = 0;
  else if (ImGui::IsKeyPressed(ImGuiKey_End, false))
    next = count - 1;
  else
    return keyboard_list_letter_target(window, current, count);
  next = SDL_max(0, SDL_min(count - 1, next));
  return next == current ? -1 : next;
}

/* Scrolls the current ImGui window so row `index` of `row_height` shows. */
void scroll_row_into_view(int index, float row_height)
{
  const float top = index * row_height;
  const float view = ImGui::GetWindowHeight();
  if (top < ImGui::GetScrollY())
    ImGui::SetScrollY(top);
  else if (top + row_height > ImGui::GetScrollY() + view)
    ImGui::SetScrollY(top + row_height - view);
}

#ifdef SHANDALAR_MOBILE
/* Android's own list is easier on a finger than a drop-down, and searches. */
void choose_combo_item(HWND window)
{
  const int count = static_cast<int>(SendMessageA(window, CB_GETCOUNT, 0, 0));
  const int current = static_cast<int>(SendMessageA(window, CB_GETCURSEL, 0, 0));
  std::string items;
  for (int i = 0; i < count; ++i) {
    char item[1024] = {};
    SendMessageA(window, CB_GETLBTEXT, i, (LPARAM)item);
    if (i > 0)
      items += '\n';
    items += item;
  }
  /* The system's list reads the game's code page, where the mark of the
   * player's own decks is one byte. */
  for (size_t at = items.find(SHANDALAR_DECK_MARK); at != std::string::npos;
       at = items.find(SHANDALAR_DECK_MARK, at))
    items.replace(at, sizeof(SHANDALAR_DECK_MARK) - 1, " \x95");
  const int chosen = count > 0 ? shandalar_mobile_choose_item(items.c_str(), current) : -1;
  if (chosen >= 0 && chosen < count) {
    SendMessageA(window, CB_SETCURSEL, chosen, 0);
    send_control_command(window, CBN_SELCHANGE);
  }
}
#endif

/* A Windows 95 vertical scroll bar for the current (scrolling) ImGui window,
 * drawn at its right edge: arrow buttons that repeat while held, a page
 * click on the track and a draggable thumb. */
void classic_vscrollbar(float line_height)
{
  const ImVec2 window_pos = ImGui::GetWindowPos();
  const ImVec2 window_size = ImGui::GetWindowSize();
  const float max_scroll = ImGui::GetScrollMaxY();
  if (max_scroll <= 0.0f)
    return;
  const float right = window_pos.x + window_size.x - ImGui::GetStyle().WindowBorderSize;
  const float left = right - kClassicScrollbar;
  const float top = window_pos.y + ImGui::GetStyle().WindowBorderSize;
  const float bottom = window_pos.y + window_size.y - ImGui::GetStyle().WindowBorderSize;
  const float arrow = SDL_min(kClassicScrollbar, (bottom - top) * 0.5f);
  const float track_top = top + arrow;
  const float track_bottom = bottom - arrow;
  const float track = track_bottom - track_top;
  const float view = bottom - top;
  const float thumb_height = SDL_max(8.0f, track * view / (view + max_scroll));
  float scroll = ImGui::GetScrollY();
  const float thumb_top = track_top + (track - thumb_height) * scroll / max_scroll;
  ImDrawList *draw_list = ImGui::GetWindowDrawList();
  draw_list->PushClipRect(ImVec2(left, top), ImVec2(right, bottom), false);

  /* Track: light gray, pressed part darker. */
  classic_fill(draw_list, left, track_top, right, track_bottom, IM_COL32(224, 224, 224, 255));

  ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
  ImGui::SetCursorScreenPos(ImVec2(left, top));
  const bool up = ImGui::InvisibleButton("##sb-up", ImVec2(kClassicScrollbar, arrow));
  const bool up_pressed = ImGui::IsItemActive() && ImGui::IsItemHovered();
  ImGui::SetCursorScreenPos(ImVec2(left, track_bottom));
  const bool down = ImGui::InvisibleButton("##sb-down", ImVec2(kClassicScrollbar, arrow));
  const bool down_pressed = ImGui::IsItemActive() && ImGui::IsItemHovered();
  ImGui::SetCursorScreenPos(ImVec2(left, track_top));
  const bool page = ImGui::InvisibleButton("##sb-track", ImVec2(kClassicScrollbar, track));
  ImGui::PopItemFlag();
  ImGui::SetCursorScreenPos(ImVec2(left, thumb_top));
  ImGui::SetNextItemAllowOverlap();
  ImGui::InvisibleButton("##sb-thumb", ImVec2(kClassicScrollbar, thumb_height));
  const bool dragging = ImGui::IsItemActive();

  if (up)
    scroll -= line_height;
  if (down)
    scroll += line_height;
  if (page) {
    const float mouse_y = ImGui::GetIO().MousePos.y;
    scroll += mouse_y < thumb_top ? -view : view;
  }
  if (dragging && track > thumb_height)
    scroll += ImGui::GetIO().MouseDelta.y * max_scroll / (track - thumb_height);
  scroll = SDL_max(0.0f, SDL_min(max_scroll, scroll));
  if (scroll != ImGui::GetScrollY())
    ImGui::SetScrollY(scroll);

  const float drawn_top = track_top + (track - thumb_height) * scroll / max_scroll;
  classic_button_face(draw_list, left, drawn_top, right, drawn_top + thumb_height, false);
  classic_button_face(draw_list, left, top, right, top + arrow, up_pressed);
  classic_arrow(draw_list, (left + right) * 0.5f + (up_pressed ? 1.0f : 0.0f),
                top + arrow * 0.5f + (up_pressed ? 1.0f : 0.0f), 3.5f, true, kClassicBlack);
  classic_button_face(draw_list, left, track_bottom, right, bottom, down_pressed);
  classic_arrow(draw_list, (left + right) * 0.5f + (down_pressed ? 1.0f : 0.0f),
                track_bottom + arrow * 0.5f + (down_pressed ? 1.0f : 0.0f), 3.5f, false,
                kClassicBlack);
  draw_list->PopClipRect();
}

bool draw_classic_combo(HWND window, const RECT &rect, bool enabled)
{
  ImDrawList *draw_list = ImGui::GetWindowDrawList();
  const float left = static_cast<float>(rect.left);
  /* Taller for a finger, about the same middle, level with its label. */
  const float top = static_cast<float>(rect.top) - kComboGrow;
  const float right = static_cast<float>(rect.right);
  /* The window rect includes the drop-down list's height. */
  const float field_height = SDL_min(static_cast<float>(rect.bottom - rect.top),
                                     ImGui::GetTextLineHeight() + 8.0f) + 2.0f * kComboGrow;
  const float bottom = top + field_height;
  const float button_width = kClassicScrollbar;
  ClassicColors colors = classic_ctl_colors(window, enabled ? WM_CTLCOLOREDIT : WM_CTLCOLORSTATIC,
                                            kClassicBlack, enabled ? kClassicWhite : kClassicFace,
                                            true);
  const int current = static_cast<int>(SendMessageA(window, CB_GETCURSEL, 0, 0));
  char preview[1024] = {};
  if (current >= 0) SendMessageA(window, CB_GETLBTEXT, current, (LPARAM)preview);

  ImGui::SetCursorScreenPos(ImVec2(left, top));
  const bool clicked = ImGui::InvisibleButton("##classic-combo", ImVec2(right - left, field_height));
  const bool pressed = ImGui::IsItemActive() && ImGui::IsItemHovered();
  classic_sunken(draw_list, left, top, right, bottom);
  if (colors.has_background)
    classic_fill(draw_list, left + 2.0f, top + 2.0f, right - 2.0f, bottom - 2.0f,
                 colors.background);
  const float button_left = right - 2.0f - button_width;
  classic_button_face(draw_list, button_left, top + 2.0f, right - 2.0f, bottom - 2.0f, pressed);
  classic_arrow(draw_list, button_left + button_width * 0.5f + (pressed ? 1.0f : 0.0f),
                top + field_height * 0.5f + (pressed ? 1.0f : 0.0f), 3.5f, false,
                enabled ? kClassicBlack : kClassicShadow);
  draw_list->PushClipRect(ImVec2(left + 2.0f, top + 2.0f), ImVec2(button_left, bottom - 2.0f), true);
  classic_text(draw_list,
               ImVec2(left + 4.0f, top + (field_height - ImGui::GetTextLineHeight()) * 0.5f),
               colors.text, enabled, preview);
  draw_list->PopClipRect();

  if (clicked && enabled) {
    SetFocus(window);
#ifdef SHANDALAR_MOBILE
    choose_combo_item(window);
#else
    ImGui::OpenPopup("##classic-combo-list");
#endif
  }
  const int count = static_cast<int>(SendMessageA(window, CB_GETCOUNT, 0, 0));
  /* With the list closed, the keys step through the items (the list itself
   * handles them while it is open). */
  if (enabled && !ImGui::IsPopupOpen("##classic-combo-list")) {
    const int moved = keyboard_list_target(window, current, count, 8);
    if (moved >= 0) {
      SendMessageA(window, CB_SETCURSEL, moved, 0);
      send_control_command(window, CBN_SELCHANGE);
    }
  }
  const float item_height = ImGui::GetTextLineHeight() + kComboRowPadding;
  float list_height = static_cast<float>(rect.bottom - rect.top) - field_height;
  if (list_height < item_height * 12.0f) list_height = item_height * 12.0f;
  /* Not past the bottom of the screen. */
  const float room = ImGui::GetIO().DisplaySize.y - bottom - 4.0f;
  if (list_height > room) list_height = SDL_max(room, item_height * 3.0f);
  if (list_height > item_height * count + 2.0f) list_height = item_height * count + 2.0f;
  ImGui::SetNextWindowPos(ImVec2(left, bottom));
  ImGui::SetNextWindowSize(ImVec2(right - left, list_height));
  ImGui::PushStyleColor(ImGuiCol_PopupBg, kClassicWhite);
  ImGui::PushStyleColor(ImGuiCol_Border, kClassicBlack);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(1.0f, 1.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
  if (ImGui::BeginPopup("##classic-combo-list", ImGuiWindowFlags_NoScrollbar)) {
    g_combo_list_open = true;
    ImDrawList *list = ImGui::GetWindowDrawList();
    const bool appearing = ImGui::IsWindowAppearing();
    const bool scrolls = item_height * count + 2.0f > list_height;
    int selected = current;
    const int moved = keyboard_list_target(
        window, current, count, static_cast<int>(list_height / item_height) - 1);
    if (moved >= 0) {
      selected = moved;
      SendMessageA(window, CB_SETCURSEL, moved, 0);
      send_control_command(window, CBN_SELCHANGE);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
        ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
      ImGui::CloseCurrentPopup();
    const float item_width = ImGui::GetContentRegionAvail().x - (scrolls ? kClassicScrollbar : 0.0f);
    for (int i = 0; i < count; ++i) {
      char item[1024] = {};
      SendMessageA(window, CB_GETLBTEXT, i, (LPARAM)item);
      ImGui::PushID(i);
      const ImVec2 origin = ImGui::GetCursorScreenPos();
      const bool chosen = ImGui::InvisibleButton("##item", ImVec2(item_width, item_height));
      const bool hot = moved >= 0 ? i == selected
                                  : ImGui::IsItemHovered() ||
                                        (i == current && !ImGui::IsAnyItemHovered());
      if (hot)
        list->AddRectFilled(origin, ImVec2(origin.x + item_width, origin.y + item_height),
                            kClassicSelection);
      list->AddText(ImVec2(origin.x + 4.0f, origin.y + kComboRowPadding * 0.5f),
                    hot ? kClassicWhite : kClassicBlack, item);
      if (appearing && i == current)
        ImGui::SetScrollHereY(0.0f);
      else if (moved >= 0 && i == selected)
        scroll_row_into_view(i, item_height);
      if (chosen) {
        SendMessageA(window, CB_SETCURSEL, i, 0);
        send_control_command(window, CBN_SELCHANGE);
        ImGui::CloseCurrentPopup();
      }
      ImGui::PopID();
    }
    classic_vscrollbar(item_height);
    ImGui::EndPopup();
  }
  ImGui::PopStyleVar(4);
  ImGui::PopStyleColor(2);
  return true;
}

bool draw_classic_listbox(HWND window, const RECT &rect, LONG style, bool enabled)
{
  ImDrawList *draw_list = ImGui::GetWindowDrawList();
  const float left = static_cast<float>(rect.left);
  const float top = static_cast<float>(rect.top);
  const float right = static_cast<float>(rect.right);
  const float bottom = static_cast<float>(rect.bottom);
  ClassicColors colors = classic_ctl_colors(window, WM_CTLCOLORLISTBOX, kClassicBlack,
                                            kClassicWhite, true);
  const float inset = (style & WS_BORDER) ? 2.0f : 0.0f;
  if (inset > 0.0f)
    classic_sunken(draw_list, left, top, right, bottom);
  if (colors.has_background)
    classic_fill(draw_list, left + inset, top + inset, right - inset, bottom - inset,
                 colors.background);
  ImGui::SetCursorScreenPos(ImVec2(left + inset, top + inset));
  ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
  if (ImGui::BeginChild("##classic-list", ImVec2(right - left - inset * 2.0f,
                                                 bottom - top - inset * 2.0f),
                        ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar)) {
    ImDrawList *list = ImGui::GetWindowDrawList();
    const int count = static_cast<int>(SendMessageA(window, LB_GETCOUNT, 0, 0));
    const bool multiple = (style & LBS_MULTIPLESEL) != 0;
    const float item_height = ImGui::GetTextLineHeight() + kListRowPadding;
    const bool scrolls = item_height * count > bottom - top - inset * 2.0f;
    const bool scrolling = touch_scroll();
    const float item_width = ImGui::GetContentRegionAvail().x - (scrolls ? kClassicScrollbar : 0.0f);
    if (enabled && !multiple) {
      const int moved = keyboard_list_target(
          window, static_cast<int>(SendMessageA(window, LB_GETCURSEL, 0, 0)), count,
          static_cast<int>((bottom - top - inset * 2.0f) / item_height) - 1);
      if (moved >= 0) {
        SendMessageA(window, LB_SETCURSEL, moved, 0);
        send_control_command(window, LBN_SELCHANGE);
        scroll_row_into_view(moved, item_height);
      }
    }
    for (int i = 0; i < count; ++i) {
      char item[1024] = {};
      SendMessageA(window, LB_GETTEXT, i, (LPARAM)item);
      const bool selected = multiple ? SendMessageA(window, LB_GETSEL, i, 0) > 0
                                     : SendMessageA(window, LB_GETCURSEL, 0, 0) == i;
      ImGui::PushID(i);
      const ImVec2 origin = ImGui::GetCursorScreenPos();
      const bool clicked = ImGui::InvisibleButton("##item", ImVec2(item_width, item_height));
      if (selected)
        list->AddRectFilled(origin, ImVec2(origin.x + item_width, origin.y + item_height),
                            kClassicSelection);
      classic_text(list, ImVec2(origin.x + 2.0f, origin.y + kListRowPadding * 0.5f),
                   selected ? kClassicWhite : colors.text, enabled, item);
      if (clicked && enabled && !scrolling) {
        if (multiple)
          SendMessageA(window, LB_SETSEL, !selected, i);
        else
          SendMessageA(window, LB_SETCURSEL, i, 0);
        SetFocus(window);
        send_control_command(window, LBN_SELCHANGE);
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
          send_control_command(window, LBN_DBLCLK);
      }
      ImGui::PopID();
    }
    classic_vscrollbar(item_height);
  }
  ImGui::EndChild();
  ImGui::PopStyleVar();
  ImGui::PopStyleColor();
  return true;
}

bool draw_classic_updown(HWND window, const RECT &rect, bool enabled)
{
  ImDrawList *draw_list = ImGui::GetWindowDrawList();
  const float left = static_cast<float>(rect.left);
  const float top = static_cast<float>(rect.top);
  const float right = static_cast<float>(rect.right);
  const float bottom = static_cast<float>(rect.bottom);
  const float middle = SDL_floorf((top + bottom) * 0.5f);
  HWND buddy = GetWindow(window, GW_HWNDNEXT);
  BOOL invalid = FALSE;
  const int position = static_cast<int>(
      SendMessageA(window, UDM_GETPOS32, 0, reinterpret_cast<LPARAM>(&invalid)));
  bool step[2] = {false, false};
  if (right - left >= (bottom - top) * 1.5f) {
    /* Wide, as phones get them: "-" and "+" side by side, not two halves too
     * low for a finger. */
    const float center = SDL_floorf((left + right) * 0.5f);
    const float center_y = SDL_floorf((top + bottom) * 0.5f);
    for (int plus = 0; plus < 2; ++plus) {
      const float part_left = plus ? center : left;
      const float part_right = plus ? right : center;
      ImGui::SetCursorScreenPos(ImVec2(part_left, top));
      ImGui::PushID(plus);
      step[plus ? 0 : 1] =
          ImGui::InvisibleButton("##updown", ImVec2(part_right - part_left, bottom - top));
      const bool pressed = ImGui::IsItemActive() && ImGui::IsItemHovered();
      ImGui::PopID();
      classic_button_face(draw_list, part_left, top, part_right, bottom, pressed);
      const float shift = pressed ? 1.0f : 0.0f;
      const float x = SDL_floorf((part_left + part_right) * 0.5f) + shift;
      const float y = center_y + shift;
      const ImU32 color = enabled ? kClassicBlack : kClassicShadow;
      classic_fill(draw_list, x - 6.0f, y - 1.0f, x + 6.0f, y + 1.0f, color);
      if (plus)
        classic_fill(draw_list, x - 1.0f, y - 6.0f, x + 1.0f, y + 6.0f, color);
    }
    if ((step[0] || step[1]) && enabled)
      step_updown(window, buddy, position, step[0] ? 1 : -1);
    return true;
  }
  for (int half = 0; half < 2; ++half) {
    const float half_top = half ? middle : top;
    const float half_bottom = half ? bottom : middle;
    ImGui::SetCursorScreenPos(ImVec2(left, half_top));
    ImGui::PushID(half);
    step[half] = ImGui::InvisibleButton("##updown", ImVec2(right - left, half_bottom - half_top));
    const bool pressed = ImGui::IsItemActive() && ImGui::IsItemHovered();
    ImGui::PopID();
    classic_button_face(draw_list, left, half_top, right, half_bottom, pressed);
    classic_arrow(draw_list, (left + right) * 0.5f + (pressed ? 1.0f : 0.0f),
                  (half_top + half_bottom) * 0.5f + (pressed ? 1.0f : 0.0f),
                  SDL_min(3.0f, (right - left) * 0.25f), half == 0,
                  enabled ? kClassicBlack : kClassicShadow);
  }
  if ((step[0] || step[1]) && enabled)
    step_updown(window, buddy, position, step[0] ? 1 : -1);
  return true;
}


/* Static text: the parent's brush fills the control, OPAQUE text gets the
 * background color behind it, and SS_SUNKEN / WS_EX_CLIENTEDGE add edges. */
bool draw_classic_static(HWND window, const char *text, const RECT &rect, LONG style,
                         bool enabled)
{
  const LONG type = style & 0x1fL;
  ImDrawList *draw_list = ImGui::GetWindowDrawList();
  float left = static_cast<float>(rect.left);
  float top = static_cast<float>(rect.top);
  float right = static_cast<float>(rect.right);
  float bottom = static_cast<float>(rect.bottom);
  /* Frames and filled rectangles (SS_BLACKRECT .. SS_WHITEFRAME). */
  if (type >= 0x04 && type <= 0x09) {
    static const ImU32 colors[] = {kClassicBlack, kClassicShadow, kClassicWhite};
    const ImU32 color = colors[(type - 0x04) % 3];
    if (type <= 0x06)
      classic_fill(draw_list, left, top, right, bottom, color);
    else
      classic_frame(draw_list, left, top, right, bottom, color, color);
    return true;
  }
  if (type == 0x03 || type == 0x0e || type == 0x0d || type == 0x0f)
    return false; /* icons, bitmaps and owner-drawn statics */
  if (draw_coin_flip_title(window, text, rect))
    return true;
  const LONG exstyle = GetWindowLongA(window, GWL_EXSTYLE);
  if (exstyle & WS_EX_CLIENTEDGE) {
    classic_sunken(draw_list, left, top, right, bottom);
    left += 2.0f; top += 2.0f; right -= 2.0f; bottom -= 2.0f;
  }
  if (style & 0x1000L) { /* SS_SUNKEN */
    classic_frame(draw_list, left, top, right, bottom, kClassicShadow, kClassicHighlight);
    left += 1.0f; top += 1.0f; right -= 1.0f; bottom -= 1.0f;
  }
  HDC dc = shandalar_window_backing_dc(window);
  HWND parent = GetParent(window);
  ImU32 text_color = kClassicBlack;
  bool opaque = false;
  ImU32 text_background = kClassicFace;
  if (dc && parent) {
    SetTextColor(dc, RGB(0, 0, 0));
    SetBkMode(dc, TRANSPARENT);
    LRESULT brush = SendMessageA(parent, WM_CTLCOLORSTATIC, (WPARAM)dc, (LPARAM)window);
    if (brush) {
      COLORREF brush_color;
      text_color = colorref_to_imu32(shandalar_dc_resolve_color(dc, GetTextColor(dc)));
      if (shandalar_brush_color((HGDIOBJ)brush, &brush_color))
        classic_fill(draw_list, left, top, right, bottom,
                     colorref_to_imu32(shandalar_dc_resolve_color(dc, brush_color)));
      opaque = GetBkMode(dc) == OPAQUE;
      text_background = colorref_to_imu32(shandalar_dc_resolve_color(dc, GetBkColor(dc)));
    }
  }
  RECT text_rect = {static_cast<LONG>(left), static_cast<LONG>(top), static_cast<LONG>(right),
                    static_cast<LONG>(bottom)};
  if (opaque && *text) {
    const char *newline = strchr(text, '\n');
    const ImVec2 size = ImGui::CalcTextSize(text, newline);
    const float text_width = SDL_min(size.x, right - left);
    float text_left = left;
    if ((style & 0x1fL) == 0x01L)
      text_left = left + (right - left - text_width) * 0.5f;
    else if ((style & 0x1fL) == 0x02L)
      text_left = right - text_width;
    classic_fill(draw_list, text_left, top, text_left + text_width,
                 SDL_min(bottom, top + ImGui::GetTextLineHeight()), text_background);
  }
  if (!enabled) {
    RECT shadow_rect = text_rect;
    OffsetRect(&shadow_rect, 1, 1);
    draw_static_text(text, shadow_rect, style, kClassicHighlight);
    text_color = kClassicShadow;
  }
  draw_static_text(text, text_rect, style, text_color);
  if (!(style & 0x80L) && !strchr(text, '\n') &&
      ImGui::CalcTextSize(text).x <= right - left) { /* not SS_NOPREFIX */
    const float text_width = ImGui::CalcTextSize(text).x;
    float text_left = left;
    if ((style & 0x1fL) == 0x01L)
      text_left = left + (right - left - text_width) * 0.5f;
    else if ((style & 0x1fL) == 0x02L)
      text_left = right - text_width;
    classic_mnemonic(draw_list, window, ImVec2(text_left, top), text_color);
  }
  HWND click_proxy = static_click_proxy(window);
  if (click_proxy) {
    ImGui::SetCursorScreenPos(ImVec2(static_cast<float>(rect.left), static_cast<float>(rect.top)));
    if (ImGui::InvisibleButton("##static-click-proxy",
                               ImVec2(static_cast<float>(rect.right - rect.left),
                                      static_cast<float>(rect.bottom - rect.top))))
      SetFocus(click_proxy);
  } else if ((style & SS_NOTIFY) && enabled) {
    ImGui::SetCursorScreenPos(ImVec2(static_cast<float>(rect.left), static_cast<float>(rect.top)));
    if (ImGui::InvisibleButton("##static-notify",
                               ImVec2(static_cast<float>(rect.right - rect.left),
                                      static_cast<float>(rect.bottom - rect.top))))
      send_control_command(window, STN_CLICKED);
  }
  return true;
}

/* Returns false for controls the classic renderer leaves to the default
 * (ImGui) path: owner-drawn buttons and image statics. */
bool draw_classic_control(HWND window, const char *class_name, char *text, size_t text_size,
                          const RECT &rect, LONG style)
{
  const bool enabled = IsWindowEnabled(window) != 0;
  if (SDL_strcasecmp(class_name, "BUTTON") == 0)
    return draw_classic_button(window, text, rect, style, enabled);
  if (SDL_strcasecmp(class_name, "EDIT") == 0)
    return draw_classic_edit(window, text, text_size, rect, style, enabled);
  if (SDL_strcasecmp(class_name, "COMBOBOX") == 0)
    return draw_classic_combo(window, rect, enabled);
  if (SDL_strcasecmp(class_name, "LISTBOX") == 0)
    return draw_classic_listbox(window, rect, style, enabled);
  if (SDL_strcasecmp(class_name, "msctls_updown32") == 0)
    return draw_classic_updown(window, rect, enabled);
  if (SDL_strcasecmp(class_name, "STATIC") == 0)
    return draw_classic_static(window, text, rect, style, enabled);
  return false;
}

void draw_builtin_control(HWND window)
{
  if (!IsWindowVisible(window))
    return;
  char class_name[32] = {};
  char text[1024] = {};
  RECT rect = {};
  GetClassNameA(window, class_name, sizeof(class_name));
  GetWindowTextA(window, text, sizeof(text));
  if (SDL_strcasecmp(class_name, "BUTTON") == 0 ||
      SDL_strcasecmp(class_name, "STATIC") == 0)
    strip_mnemonic_markers(text);
  GetWindowRect(window, &rect);
  float width = static_cast<float>(rect.right - rect.left);
  float height = static_cast<float>(rect.bottom - rect.top);
  if (width <= 0.0f || height <= 0.0f)
    return;

  ImGui::SetCursorScreenPos(ImVec2(static_cast<float>(rect.left), static_cast<float>(rect.top)));
  ImGui::PushID(window);
  ImFont *control_font = dialog_control_font(window);
  if (control_font)
    ImGui::PushFont(control_font);
  const bool use_dialog_text_color = is_dialog_control(window);
  if (use_dialog_text_color)
    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32_BLACK);
  LONG style = GetWindowLongA(window, GWL_STYLE);
  if (g_classic_controls &&
      draw_classic_control(window, class_name, text, sizeof(text), rect, style)) {
    /* drawn */
  } else if (SDL_strcasecmp(class_name, "BUTTON") == 0) {
    LONG type = style & BS_TYPEMASK;
    /* Like Windows, check boxes, radio buttons and group boxes take their
     * text color from the parent's WM_CTLCOLORSTATIC, as static text does. */
    const bool static_colored = use_dialog_text_color &&
        (type == BS_GROUPBOX || type == BS_CHECKBOX || type == BS_AUTOCHECKBOX ||
         type == BS_AUTORADIOBUTTON);
    if (static_colored)
      ImGui::PushStyleColor(ImGuiCol_Text, legacy_static_text_color(window));
    if (type == BS_OWNERDRAW) {
      draw_owner_draw_button(window, rect, width, height);
    } else if (type == BS_GROUPBOX) {
      ImDrawList *draw_list = ImGui::GetWindowDrawList();
      const float label_x = static_cast<float>(rect.left + 10);
      const float label_y = static_cast<float>(rect.top);
      const float border_y = label_y + ImGui::GetTextLineHeight() * 0.5f;
      const float label_right = label_x + ImGui::CalcTextSize(text).x;
      const ImU32 border_color = ImGui::GetColorU32(ImGuiCol_Border);
      draw_list->AddLine(ImVec2(static_cast<float>(rect.left), border_y),
                         ImVec2(label_x - 3.0f, border_y), border_color);
      draw_list->AddLine(ImVec2(label_right + 3.0f, border_y),
                         ImVec2(static_cast<float>(rect.right), border_y),
                         border_color);
      draw_list->AddLine(ImVec2(static_cast<float>(rect.left), border_y),
                         ImVec2(static_cast<float>(rect.left),
                                static_cast<float>(rect.bottom)),
                         border_color);
      draw_list->AddLine(ImVec2(static_cast<float>(rect.right), border_y),
                         ImVec2(static_cast<float>(rect.right),
                                static_cast<float>(rect.bottom)),
                         border_color);
      draw_list->AddLine(ImVec2(static_cast<float>(rect.left),
                                static_cast<float>(rect.bottom)),
                         ImVec2(static_cast<float>(rect.right),
                                static_cast<float>(rect.bottom)),
                         border_color);
      draw_list->AddText(ImVec2(label_x, label_y),
                         ImGui::GetColorU32(ImGuiCol_Text), text);
    } else if (type == BS_CHECKBOX || type == BS_AUTOCHECKBOX) {
      bool checked = SendMessageA(window, BM_GETCHECK, 0, 0) == BST_CHECKED;
      if (ImGui::Checkbox(text[0] ? text : "##check", &checked)) {
        SendMessageA(window, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
        SetFocus(window);
        send_control_command(window, BN_CLICKED);
      }
    } else if (type == BS_AUTORADIOBUTTON) {
      bool checked = SendMessageA(window, BM_GETCHECK, 0, 0) == BST_CHECKED;
      if (ImGui::RadioButton(text[0] ? text : " ", checked)) {
        HWND group = window;
        HWND candidate;
        while (!(GetWindowLongA(group, GWL_STYLE) & WS_GROUP) &&
               (candidate = GetWindow(group, GW_HWNDNEXT)) != nullptr) {
          group = candidate;
        }
        for (candidate = group; candidate; candidate = GetWindow(candidate, GW_HWNDPREV)) {
          if (candidate != group && (GetWindowLongA(candidate, GWL_STYLE) & WS_GROUP))
            break;
          char sibling_class[32] = {};
          GetClassNameA(candidate, sibling_class, sizeof(sibling_class));
          if (SDL_strcasecmp(sibling_class, "BUTTON") == 0 &&
              (GetWindowLongA(candidate, GWL_STYLE) & BS_TYPEMASK) ==
                  BS_AUTORADIOBUTTON)
            SendMessageA(candidate, BM_SETCHECK,
                         candidate == window ? BST_CHECKED : BST_UNCHECKED, 0);
        }
        SetFocus(window);
        send_control_command(window, BN_CLICKED);
      }
    } else if (ImGui::Button(text[0] ? text : " ", ImVec2(width, height))) {
      SetFocus(window);
      send_control_command(window, BN_CLICKED);
    }
    if (static_colored)
      ImGui::PopStyleColor();
  } else if (SDL_strcasecmp(class_name, "STATIC") == 0) {
    if (!draw_coin_flip_title(window, text, rect)) {
      HWND click_proxy;
      if (style & WS_BORDER) {
        // These bordered static controls are calculated, read-only values.
        ImDrawList *draw_list = ImGui::GetWindowDrawList();
        const ImVec2 top_left(static_cast<float>(rect.left),
                              static_cast<float>(rect.top));
        const ImVec2 bottom_right(static_cast<float>(rect.right),
                                  static_cast<float>(rect.bottom));
        const ImVec2 text_size = ImGui::CalcTextSize(text);
        draw_list->AddRectFilled(top_left, bottom_right,
                                 IM_COL32(162, 76, 70, 255));
        draw_list->AddRect(top_left, bottom_right,
                           IM_COL32(225, 198, 184, 255));
        draw_list->PushClipRect(top_left, bottom_right, true);
        draw_list->AddText(ImVec2(top_left.x + (width - text_size.x) * 0.5f,
                                  top_left.y + (height - text_size.y) * 0.5f),
                           IM_COL32(242, 248, 247, 255), text);
        draw_list->PopClipRect();
      } else {
        draw_static_text(text, rect, style, legacy_static_text_color(window));
      }
      click_proxy = static_click_proxy(window);
      if (click_proxy && ImGui::InvisibleButton("##static-click-proxy",
                                                ImVec2(width, height)))
        SetFocus(click_proxy);
    }
  } else if (SDL_strcasecmp(class_name, "EDIT") == 0) {
    ImGuiInputTextFlags flags = 0;
    if (style & ES_READONLY) flags |= ImGuiInputTextFlags_ReadOnly;
    HWND next_control = GetWindow(window, GW_HWNDPREV);
    char next_class[32] = {};
    const bool spin_buddy =
        next_control && GetClassNameA(next_control, next_class, sizeof(next_class)) &&
        SDL_strcasecmp(next_class, "msctls_updown32") == 0;
    if (spin_buddy)
      flags |= ImGuiInputTextFlags_CharsDecimal |
               ImGuiInputTextFlags_CharsNoBlank;
    bool changed;
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(255, 255, 255, 255));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(255, 255, 255, 255));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(255, 255, 255, 255));
    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(20, 20, 20, 255));
    if (style & WS_BORDER)
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::SetNextItemWidth(width);
    if (spin_buddy && !(style & ES_MULTILINE)) {
      float padding_y = (height - ImGui::GetTextLineHeight()) * 0.5f;
      if (padding_y < 0.0f) padding_y = 0.0f;
      ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                          ImVec2(ImGui::GetStyle().FramePadding.x, padding_y));
    }
    if (style & ES_MULTILINE)
      changed = ImGui::InputTextMultiline("##edit", text, sizeof(text), ImVec2(width, height), flags);
    else
      changed = ImGui::InputText("##edit", text, sizeof(text), flags);
    if (spin_buddy && !(style & ES_MULTILINE))
      ImGui::PopStyleVar();
    if (style & WS_BORDER)
      ImGui::PopStyleVar();
    ImGui::PopStyleColor(4);
    if (ImGui::IsItemFocused()) SetFocus(window);
    /* ImGui hands its text back when an edit closes. By then the dialog may
     * have replaced an invalid entry in EN_KILLFOCUS; keep that. */
    if (changed && GetFocus() == window) {
      SetWindowTextA(window, text);
      send_control_command(window, EN_CHANGE);
    }
  } else if (SDL_strcasecmp(class_name, "LISTBOX") == 0) {
    if (ImGui::BeginListBox("##list", ImVec2(width, height))) {
      const bool hovered = ImGui::IsWindowHovered(
          ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
      if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        g_listbox_drag_candidate = window;
      if (g_listbox_drag_candidate == window &&
          ImGui::IsMouseDragging(ImGuiMouseButton_Left))
        g_listbox_drag_target = window;
      const bool drag_scrolling = g_listbox_drag_target == window;
      if (drag_scrolling)
        ImGui::SetScrollY(ImGui::GetScrollY() - ImGui::GetIO().MouseDelta.y);

      int count = static_cast<int>(SendMessageA(window, LB_GETCOUNT, 0, 0));
      bool multiple = (style & LBS_MULTIPLESEL) != 0;
      if (!multiple) {
        const float row = ImGui::GetTextLineHeightWithSpacing();
        const int moved = keyboard_list_target(
            window, static_cast<int>(SendMessageA(window, LB_GETCURSEL, 0, 0)), count,
            static_cast<int>(height / row) - 1);
        if (moved >= 0) {
          SendMessageA(window, LB_SETCURSEL, moved, 0);
          send_control_command(window, LBN_SELCHANGE);
          scroll_row_into_view(moved, row);
        }
      }
      ImGuiListClipper clipper;
      clipper.Begin(count);
      while (clipper.Step()) {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
          text[0] = '\0';
          SendMessageA(window, LB_GETTEXT, i, (LPARAM)text);
          bool selected = multiple ? SendMessageA(window, LB_GETSEL, i, 0) > 0 :
                                     SendMessageA(window, LB_GETCURSEL, 0, 0) == i;
          ImGui::PushID(i);
          if (ImGui::Selectable(text, selected) && !drag_scrolling) {
            if (multiple)
              SendMessageA(window, LB_SETSEL, !selected, i);
            else
              SendMessageA(window, LB_SETCURSEL, i, 0);
            SetFocus(window);
            send_control_command(window, LBN_SELCHANGE);
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
              send_control_command(window, LBN_DBLCLK);
          }
          ImGui::PopID();
        }
      }
      ImGui::EndListBox();
    }
  } else if (SDL_strcasecmp(class_name, "COMBOBOX") == 0) {
    int current = static_cast<int>(SendMessageA(window, CB_GETCURSEL, 0, 0));
    {
      const int moved = keyboard_list_target(
          window, current, static_cast<int>(SendMessageA(window, CB_GETCOUNT, 0, 0)), 8);
      if (moved >= 0) {
        SendMessageA(window, CB_SETCURSEL, moved, 0);
        send_control_command(window, CBN_SELCHANGE);
        current = moved;
      }
    }
    char preview[1024] = {};
    if (current >= 0) SendMessageA(window, CB_GETLBTEXT, current, (LPARAM)preview);
    ImGui::SetNextItemWidth(width);
#ifdef SHANDALAR_MOBILE
    if (ImGui::BeginCombo("##combo", preview)) {
      ImGui::CloseCurrentPopup();
      ImGui::EndCombo();
      SetFocus(window);
      choose_combo_item(window);
    }
#else
    if (ImGui::BeginCombo("##combo", preview)) {
      g_combo_list_open = true;
      int count = static_cast<int>(SendMessageA(window, CB_GETCOUNT, 0, 0));
      for (int i = 0; i < count; ++i) {
        text[0] = '\0';
        SendMessageA(window, CB_GETLBTEXT, i, (LPARAM)text);
        if (ImGui::Selectable(text, current == i)) {
          SendMessageA(window, CB_SETCURSEL, i, 0);
          SetFocus(window);
          send_control_command(window, CBN_SELCHANGE);
        }
      }
      ImGui::EndCombo();
    }
#endif
  } else if (SDL_strcasecmp(class_name, "msctls_updown32") == 0) {
    HWND buddy = GetWindow(window, GW_HWNDNEXT);
    RECT buddy_rect = {};
    if (buddy && GetWindowRect(buddy, &buddy_rect)) {
      BOOL invalid = FALSE;
      const int position = static_cast<int>(SendMessageA(
          window, UDM_GETPOS32, 0, reinterpret_cast<LPARAM>(&invalid)));
      ImGui::SetCursorScreenPos(ImVec2(static_cast<float>(buddy_rect.left) - width,
                                        static_cast<float>(rect.top)));
      const bool decrement = ImGui::Button("-", ImVec2(width, height));
      ImGui::SetCursorScreenPos(ImVec2(static_cast<float>(rect.left),
                                        static_cast<float>(rect.top)));
      const bool increment = ImGui::Button("+", ImVec2(width, height));
      if (decrement || increment)
        step_updown(window, buddy, position, increment ? 1 : -1);
    }
  }
  if (use_dialog_text_color)
    ImGui::PopStyleColor();
  if (control_font)
    ImGui::PopFont();
  ImGui::PopID();
}

bool popup_covers(HWND popup, const RECT &rect)
{
  RECT cover = {};
  return (GetWindowLongA(popup, GWL_STYLE) & WS_POPUP) == WS_POPUP && IsWindowVisible(popup) &&
         GetWindowRect(popup, &cover) && cover.left <= rect.left && cover.top <= rect.top &&
         cover.right >= rect.right && cover.bottom >= rect.bottom;
}

/* Controls are drawn above all window pictures, so leave out those a popup
 * over the same owner hides, e.g. the deck builder opened from a dialog. */
bool covered_by_popup(HWND window)
{
  RECT rect = {};
  if (!GetWindowRect(window, &rect))
    return false;
  for (HWND above = shandalar_win32_linked_window(window, GW_HWNDPREV); above;
       above = shandalar_win32_linked_window(above, GW_HWNDPREV))
    if (popup_covers(above, rect))
      return true;
  return false;
}

/* The same for anything behind a popup that the owner has open. */
bool covered_by_popup_of(HWND owner, HWND window)
{
  RECT rect = {};
  if (!owner || !GetWindowRect(window, &rect))
    return false;
  for (HWND child = shandalar_win32_linked_window(owner, GW_CHILD); child; child = shandalar_win32_linked_window(child, GW_HWNDNEXT))
    if (popup_covers(child, rect))
      return true;
  return false;
}

void draw_control_tree(HWND window, HWND modal)
{
  if (!IsWindowVisible(window))
    return;
  if (modal && window == modal)
    return;
  if (is_builtin_control(window) && covered_by_popup(window))
    return;
  bool disabled_by_modal = modal && !is_descendant_or_self(window, modal);
  bool disabled = disabled_by_modal || !IsWindowEnabled(window);
  if (disabled) {
    if (disabled_by_modal)
      ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 1.0f);
    ImGui::BeginDisabled();
  }
  if (is_builtin_control(window)) {
    // Modal controls are submitted later in this same ImGui window.  Allow
    // their items to overlap disabled controls beneath the dialog; otherwise
    // an underlying button can silently consume the dialog's hit area.
    if (disabled_by_modal)
      ImGui::SetNextItemAllowOverlap();
    draw_builtin_control(window);
  } else {
    draw_window_scrollbars(window);
  }
  if (disabled) {
    ImGui::EndDisabled();
    if (disabled_by_modal)
      ImGui::PopStyleVar();
  }
  HWND child = shandalar_win32_linked_window(window, GW_CHILD);
  if (child) child = shandalar_win32_linked_window(child, GW_HWNDLAST);
  ImDrawList *draw_list = ImGui::GetWindowDrawList();
  const bool clipped = child && push_child_clip_rect(window, draw_list);
  for (; child; child = shandalar_win32_linked_window(child, GW_HWNDPREV)) {
    const bool popup = push_popup_clip_rect(child, draw_list);
    draw_control_tree(child, modal);
    if (popup)
      draw_list->PopClipRect();
  }
  if (clipped)
    draw_list->PopClipRect();
}

void draw_popups_of_hidden_owners(SDL_Renderer *renderer, HWND owner,
                                  ImDrawList *draw_list)
{
  HWND child = shandalar_win32_linked_window(owner, GW_CHILD);
  if (child)
    child = shandalar_win32_linked_window(child, GW_HWNDLAST);
  for (; child; child = shandalar_win32_linked_window(child, GW_HWNDPREV)) {
    if (IsWindowVisible(child) && !IsWindowVisible(owner) &&
        (GetWindowLongA(child, GWL_STYLE) & WS_POPUP) == WS_POPUP) {
      draw_window_tree(renderer, child, draw_list);
    } else {
      draw_popups_of_hidden_owners(renderer, child, draw_list);
    }
  }
}

/* Their controls and scroll bars too: the deck builder hides its owner. */
void draw_control_popups_of_hidden_owners(HWND owner, HWND modal)
{
  HWND child = shandalar_win32_linked_window(owner, GW_CHILD);
  if (child)
    child = shandalar_win32_linked_window(child, GW_HWNDLAST);
  for (; child; child = shandalar_win32_linked_window(child, GW_HWNDPREV)) {
    if (IsWindowVisible(child) && !IsWindowVisible(owner) &&
        (GetWindowLongA(child, GWL_STYLE) & WS_POPUP) == WS_POPUP)
      draw_control_tree(child, modal);
    else
      draw_control_popups_of_hidden_owners(child, modal);
  }
}

void draw_window_overlay_tree(HWND window, ImDrawList *draw_list)
{
  RECT rect = {};
  if (!window || !IsWindowVisible(window) || !GetWindowRect(window, &rect))
    return;
  if (!is_builtin_control(window)) {
    int texture_width = 0;
    int texture_height = 0;
    SDL_Texture *texture =
        shandalar_win32_sdl_compositor_texture(window, &texture_width,
                                                &texture_height);
    if (texture && texture_width > 0 && texture_height > 0) {
      if (shandalar_win32_should_render_caption(window)) {
        int caption_height = GetSystemMetrics(SM_CYCAPTION);
        draw_list->AddImage(reinterpret_cast<ImTextureID>(texture),
                            ImVec2(static_cast<float>(rect.left),
                                   static_cast<float>(rect.top + caption_height)),
                            ImVec2(static_cast<float>(rect.right), static_cast<float>(rect.bottom)),
                            ImVec2(0.0f, 0.0f),
                            ImVec2(1.0f, static_cast<float>(texture_height - caption_height) /
                                             texture_height));
      } else {
        draw_list->AddImage(reinterpret_cast<ImTextureID>(texture),
                            ImVec2(static_cast<float>(rect.left), static_cast<float>(rect.top)),
                            ImVec2(static_cast<float>(rect.right), static_cast<float>(rect.bottom)));
      }
    }
  }
  HWND child = shandalar_win32_linked_window(window, GW_CHILD);
  if (child) child = shandalar_win32_linked_window(child, GW_HWNDLAST);
  const bool clipped = child && push_child_clip_rect(window, draw_list);
  for (; child; child = shandalar_win32_linked_window(child, GW_HWNDPREV)) {
    const bool popup = push_popup_clip_rect(child, draw_list);
    draw_window_overlay_tree(child, draw_list);
    if (popup)
      draw_list->PopClipRect();
  }
  if (clipped)
    draw_list->PopClipRect();
}

void draw_window_caption(HWND window)
{
  char title[512] = {};
  RECT rect = {};
  int caption_height;
  const bool has_close_button =
      (GetWindowLongA(window, GWL_STYLE) & WS_SYSMENU) != 0;
  if (!window || !IsWindowVisible(window) || !GetWindowRect(window, &rect))
    return;
  if (!shandalar_win32_should_render_caption(window) || covered_by_popup_of(window, window))
    return;
  caption_height = GetSystemMetrics(SM_CYCAPTION);
  GetWindowTextA(window, title, sizeof(title));
  ImGui::PushID(window);
  ImGui::SetCursorScreenPos(ImVec2(static_cast<float>(rect.left),
                                   static_cast<float>(rect.top)));
  ImGui::InvisibleButton("##dialog-caption",
                         ImVec2(static_cast<float>(rect.right - rect.left -
                                                   (has_close_button ? caption_height : 0)),
                                static_cast<float>(caption_height)));
  ImDrawList *draw_list = ImGui::GetWindowDrawList();
  draw_list->AddRectFilled(ImVec2(static_cast<float>(rect.left), static_cast<float>(rect.top)),
                           ImVec2(static_cast<float>(rect.right),
                                  static_cast<float>(rect.top + caption_height)),
                           IM_COL32(35, 70, 120, 255));
  draw_list->AddText(ImVec2(static_cast<float>(rect.left + 6),
                            static_cast<float>(rect.top + 2)),
                     IM_COL32_WHITE, title);
  if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
    ImVec2 delta = ImGui::GetIO().MouseDelta;
    POINT position = {rect.left + static_cast<int>(delta.x),
                      rect.top + static_cast<int>(delta.y)};
    HWND parent = GetParent(window);
    if (parent && (GetWindowLongA(window, GWL_STYLE) & WS_CHILD))
      ScreenToClient(parent, &position);
    MoveWindow(window, position.x, position.y, rect.right - rect.left,
               rect.bottom - rect.top, TRUE);
  }
  if (has_close_button) {
    ImGui::SetCursorScreenPos(ImVec2(static_cast<float>(rect.right - caption_height),
                                     static_cast<float>(rect.top)));
    if (ImGui::Button("X", ImVec2(static_cast<float>(caption_height),
                                   static_cast<float>(caption_height))))
      PostMessageA(window, WM_CLOSE, 0, 0);
  }
  ImGui::PopID();
}

void draw_window_caption_tree(HWND window, HWND skip)
{
  HWND child;
  if (!window || !IsWindowVisible(window) || window == skip)
    return;
  draw_window_caption(window);
  child = shandalar_win32_linked_window(window, GW_CHILD);
  if (child)
    child = shandalar_win32_linked_window(child, GW_HWNDLAST);
  for (; child; child = shandalar_win32_linked_window(child, GW_HWNDPREV))
    draw_window_caption_tree(child, skip);
}

bool draw_popup_menu_items(HMENU menu)
{
  int count = shandalar_win32_menu_item_count(menu);
  const bool scrolling = touch_scroll();
  for (int i = 0; i < count; ++i) {
    UINT flags;
    UINT_PTR id;
    LPCSTR text;
    if (!shandalar_win32_menu_item(menu, i, &flags, &id, &text))
      continue;
    if (flags & MF_SEPARATOR) {
      ImGui::Separator();
      continue;
    }
    char label[1024];
    size_t source_index = 0;
    size_t label_index = 0;
    bool enabled = (flags & (MF_DISABLED | MF_GRAYED)) == 0;
    bool checked = (flags & MF_CHECKED) != 0;
    text = text && text[0] ? text : " ";
    while (text[source_index] && label_index + 1 < sizeof(label)) {
      if (text[source_index] == '&' && text[source_index + 1] != '&') {
        ++source_index;
        continue;
      }
      label[label_index++] = text[source_index++];
      if (text[source_index - 1] == '&' && text[source_index] == '&')
        ++source_index;
    }
    label[label_index] = '\0';
    ImGui::PushID(i);
    if (flags & MF_POPUP) {
      if (ImGui::BeginMenu(label, enabled)) {
        if (draw_popup_menu_items(reinterpret_cast<HMENU>(id))) {
          ImGui::EndMenu();
          ImGui::PopID();
          return true;
        }
        ImGui::EndMenu();
      }
    } else if (ImGui::MenuItem(label, nullptr, checked, enabled) && !scrolling) {
      shandalar_win32_choose_menu_item(id);
      ImGui::PopID();
      return true;
    }
    ImGui::PopID();
  }
  return false;
}

void draw_popup_menu(void)
{
  static HMENU opened_menu;
  HWND owner;
  int x;
  int y;
  HMENU menu = shandalar_win32_active_popup(&owner, &x, &y);
  if (!menu) {
    opened_menu = nullptr;
    return;
  }
  if (menu != opened_menu) {
    ImGui::SetNextWindowPos(ImVec2(static_cast<float>(x), static_cast<float>(y)));
    ImGui::OpenPopup("##win32-popup");
    opened_menu = menu;
  }

  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
#ifdef SHANDALAR_MOBILE
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f, 18.0f));
  ImFont *font = cached_font(kMenuFont, kMenuFontSize);
#else
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 8.0f));
  ImFont *font = nullptr;
#endif
  if (font)
    ImGui::PushFont(font);
  if (ImGui::BeginPopup("##win32-popup")) {
    if (draw_popup_menu_items(menu)) {
      opened_menu = nullptr;
      ImGui::CloseCurrentPopup();
    }
    else if (g_settings_action) {
      ImGui::Separator();
      if (ImGui::MenuItem("Settings...")) {
        shandalar_win32_dismiss_popup();
        opened_menu = nullptr;
        ImGui::CloseCurrentPopup();
        g_settings_action();
      }
    }
#ifdef SHANDALAR_MOBILE
    if (opened_menu == menu) {
      if (!g_settings_action)
        ImGui::Separator();
      if (ImGui::MenuItem("Report a problem...")) {
        shandalar_win32_dismiss_popup();
        opened_menu = nullptr;
        ImGui::CloseCurrentPopup();
        shandalar_report_by_player();
      }
    }
#endif
    ImGui::EndPopup();
  } else if (opened_menu == menu) {
    shandalar_win32_dismiss_popup();
    opened_menu = nullptr;
  }
  if (font)
    ImGui::PopFont();
  ImGui::PopStyleVar(2);
}

void draw_territory_menu_button(HWND territory, int index,
                                bool interaction_enabled)
{
  #ifdef SHANDALAR_MOBILE
  const float size = 44.0f;
#else
  const float size = 30.0f;
#endif
  const float inset = 5.0f;
  const float corner = 4.0f;
  RECT rect = {};
  POINT popup_point;
  ImVec2 position;
  ImVec2 plaque_min;
  ImVec2 plaque_max;
  ImVec2 plaque_points[8];
  ImDrawList *draw_list;
  ImU32 fill;
  ImU32 border;
  const ImU32 shadow = IM_COL32(8, 14, 30, 190);
  ImU32 glyph;
  bool hovered;
  bool held;

  if (!territory || !IsWindow(territory) || !IsWindowVisible(territory) ||
      !GetWindowRect(territory, &rect) ||
      rect.right - rect.left < static_cast<int>(size + inset * 2.0f) ||
      rect.bottom - rect.top < static_cast<int>(size + inset * 2.0f))
    return;

  position = ImVec2(static_cast<float>(rect.right) - size - inset,
                    static_cast<float>(rect.bottom) - size - inset);
  ImGui::PushID(index);
  ImGui::SetCursorScreenPos(position);
  if (!interaction_enabled)
    ImGui::BeginDisabled();
  ImGui::InvisibleButton("##territory-menu-button", ImVec2(size, size));
  hovered = interaction_enabled && ImGui::IsItemHovered();
  held = interaction_enabled && ImGui::IsItemActive();
  if (interaction_enabled && ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
    popup_point.x = rect.right - rect.left -
                    static_cast<LONG>(inset + size * 0.5f);
    popup_point.y = rect.bottom - rect.top -
                    static_cast<LONG>(inset + size);
    SendMessageA(territory, WM_RBUTTONDOWN, 0,
                 MAKELPARAM(popup_point.x, popup_point.y));
  }
  if (!interaction_enabled)
    ImGui::EndDisabled();
  ImGui::PopID();

  draw_list = ImGui::GetWindowDrawList();
  plaque_min = ImVec2(position.x + 1.0f, position.y + 1.0f);
  plaque_max = ImVec2(position.x + size - 1.0f, position.y + size - 1.0f);
  plaque_points[0] = ImVec2(plaque_min.x + corner, plaque_min.y);
  plaque_points[1] = ImVec2(plaque_max.x - corner, plaque_min.y);
  plaque_points[2] = ImVec2(plaque_max.x, plaque_min.y + corner);
  plaque_points[3] = ImVec2(plaque_max.x, plaque_max.y - corner);
  plaque_points[4] = ImVec2(plaque_max.x - corner, plaque_max.y);
  plaque_points[5] = ImVec2(plaque_min.x + corner, plaque_max.y);
  plaque_points[6] = ImVec2(plaque_min.x, plaque_max.y - corner);
  plaque_points[7] = ImVec2(plaque_min.x, plaque_min.y + corner);

  fill = held ? IM_COL32(32, 43, 75, 248)
              : hovered ? IM_COL32(66, 83, 125, 246)
                        : IM_COL32(43, 57, 94, 238);
  border = hovered ? IM_COL32(190, 211, 220, 255)
                   : IM_COL32(107, 134, 166, 255);
  glyph = hovered ? IM_COL32(225, 237, 239, 255)
                  : IM_COL32(157, 181, 201, 255);

  for (int point_index = 0; point_index < 8; ++point_index) {
    plaque_points[point_index].x += 1.0f;
    plaque_points[point_index].y += 2.0f;
  }
  draw_list->AddConvexPolyFilled(plaque_points, 8, shadow);
  for (int point_index = 0; point_index < 8; ++point_index) {
    plaque_points[point_index].x -= 1.0f;
    plaque_points[point_index].y -= 2.0f;
  }
  draw_list->AddConvexPolyFilled(plaque_points, 8, fill);
  draw_list->AddPolyline(plaque_points, 8, border, ImDrawFlags_Closed, 1.0f);
  if (g_shared_menu_sprite_width > 0 && g_shared_menu_sprite_height > 0) {
    const float icon_size = size * 22.0f / 30.0f;
    const float icon_left = position.x + (size - icon_size) * 0.5f;
    const float icon_top = position.y + (size - icon_size) * 0.5f;
    for (int y = 0; y < g_shared_menu_sprite_height; ++y) {
      int x = 0;
      while (x < g_shared_menu_sprite_width) {
        const ImU32 color =
            g_shared_menu_sprite_pixels[y * g_shared_menu_sprite_width + x];
        if (color == 0) {
          ++x;
          continue;
        }
        int run_end = x + 1;
        while (run_end < g_shared_menu_sprite_width &&
               g_shared_menu_sprite_pixels[y * g_shared_menu_sprite_width +
                                            run_end] == color)
          ++run_end;
        draw_list->AddRectFilled(
            ImVec2(icon_left + icon_size * x / g_shared_menu_sprite_width,
                   icon_top + icon_size * y / g_shared_menu_sprite_height),
            ImVec2(icon_left + icon_size * run_end / g_shared_menu_sprite_width,
                   icon_top + icon_size * (y + 1) /
                                  g_shared_menu_sprite_height),
            color);
        x = run_end;
      }
    }
  } else {
    for (int line_index = 0; line_index < 3; ++line_index) {
      const float y = position.y + size * 0.5f + (line_index - 1) * size / 6.0f;
      draw_list->AddLine(ImVec2(position.x + size * 0.3f, y + 1.0f),
                         ImVec2(position.x + size * 0.7f, y + 1.0f), shadow, 2.0f);
      draw_list->AddLine(ImVec2(position.x + size * 0.3f, y),
                         ImVec2(position.x + size * 0.7f, y), glyph, 2.0f);
    }
  }
}

void draw_controls(void)
{
  RECT desktop_rect = {};
  GetClientRect(GetDesktopWindow(), &desktop_rect);
  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(ImVec2(static_cast<float>(desktop_rect.right),
                                  static_cast<float>(desktop_rect.bottom)));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                           ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoBackground |
                           ImGuiWindowFlags_NoSavedSettings |
                           ImGuiWindowFlags_NoBringToFrontOnFocus;
  ImGui::Begin("##win32-controls", nullptr, flags);
  HWND modal = shandalar_win32_active_dialog();
  if (modal)
    BringWindowToTop(modal);
  HWND desktop = GetDesktopWindow();
  HWND window = shandalar_win32_linked_window(desktop, GW_CHILD);
  if (window) window = shandalar_win32_linked_window(window, GW_HWNDLAST);
  for (; window; window = shandalar_win32_linked_window(window, GW_HWNDPREV))
    draw_control_tree(window, modal);
  draw_control_popups_of_hidden_owners(desktop, modal);
  if (modal) {
    draw_window_overlay_tree(modal, ImGui::GetWindowDrawList());
    draw_control_tree(modal, nullptr);
  }
  window = shandalar_win32_linked_window(desktop, GW_CHILD);
  if (window)
    window = shandalar_win32_linked_window(window, GW_HWNDLAST);
  for (; window; window = shandalar_win32_linked_window(window, GW_HWNDPREV))
    draw_window_caption_tree(window, modal);
  draw_window_caption(modal);
  for (int index = 0; index < 2; ++index)
    if (!covered_by_popup_of(modal, g_territory_menu_windows[index]))
      draw_territory_menu_button(g_territory_menu_windows[index], index,
                                 modal == nullptr);
  draw_popup_menu();
  ImGui::End();
  ImGui::PopStyleVar();
  if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
    g_listbox_drag_candidate = nullptr;
    g_listbox_drag_target = nullptr;
  }
}

}  // namespace

static void (*g_backend_set_ime_data)(ImGuiContext *, ImGuiViewport *, ImGuiPlatformImeData *);

#ifdef SHANDALAR_MOBILE
/* Android slides the window so that the on-screen keyboard does not cover the
 * text being typed. Tell it where that is on the screen, not in the game. */
static void set_ime_data(ImGuiContext *context, ImGuiViewport *viewport,
                         ImGuiPlatformImeData *data)
{
  ImGuiPlatformImeData window_data = *data;
  float x, top, bottom;
  if (SDL_RenderCoordinatesToWindow(g_renderer, data->InputPos.x, data->InputPos.y, &x, &top) &&
      SDL_RenderCoordinatesToWindow(g_renderer, data->InputPos.x,
                                    data->InputPos.y + data->InputLineHeight, &x, &bottom)) {
    window_data.InputPos = ImVec2(x, top);
    window_data.InputLineHeight = bottom - top;
  }
  g_backend_set_ime_data(context, viewport, &window_data);
}
#else
/* The backend stops SDL's text input when a text box loses the focus, but the
 * game takes typed text at any time: Space and letters reach it only that way.
 * Without this they stay dead until the screen ends (in Magic Duel, until it
 * quits), while Enter still works. */
static void set_ime_data(ImGuiContext *context, ImGuiViewport *viewport,
                         ImGuiPlatformImeData *data)
{
  SDL_Window *window = SDL_GetWindowFromID(
      static_cast<SDL_WindowID>(reinterpret_cast<intptr_t>(viewport->PlatformHandle)));
  const bool was_active = window && SDL_TextInputActive(window);
  g_backend_set_ime_data(context, viewport, data);
  if (was_active && !SDL_TextInputActive(window))
    SDL_StartTextInput(window);
}
#endif

extern "C" int shandalar_win32_imgui_init(SDL_Window *window, SDL_Renderer *renderer)
{
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::StyleColorsClassic();
  ImGuiIO &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  measure_font_density(renderer);
  const ImFontConfig config = font_config();
  io.Fonts->AddFontDefault(&config);
  const char *font_root = shandalar_default_font_root();
  for (DialogFont &candidate : g_dialog_fonts) {
    candidate.font = nullptr;
    if (font_root && *font_root) {
      char path[1024];
      SDL_snprintf(path, sizeof(path), "%s/%s", font_root, candidate.file);
      resolve_font_path(path, sizeof(path));
      candidate.font = io.Fonts->AddFontFromFileTTF(
          path, static_cast<float>(candidate.pixel_size), &config);
    }
  }
  g_renderer = renderer;
  if (!shandalar_win32_sdl_compositor_init(renderer) ||
      !ImGui_ImplSDL3_InitForSDLRenderer(window, renderer) ||
      !ImGui_ImplSDLRenderer3_Init(renderer))
  {
    shandalar_win32_imgui_shutdown();
    return 0;
  }
  g_backend_set_ime_data = ImGui::GetPlatformIO().Platform_SetImeDataFn;
  ImGui::GetPlatformIO().Platform_SetImeDataFn = set_ime_data;
#ifdef SHANDALAR_MOBILE
  cached_font(kMenuFont, kMenuFontSize); /* ready before the first menu opens */
#endif
  return 1;
}

extern "C" int shandalar_win32_imgui_process_event(SDL_Renderer *renderer,
                                                     const SDL_Event *event)
{
  SDL_Event logical_event;
  if (!event || !ImGui::GetCurrentContext()) return 0;
  logical_event = *event;
  if (event->type == SDL_EVENT_MOUSE_MOTION)
    SDL_RenderCoordinatesFromWindow(renderer, event->motion.x, event->motion.y,
                                    &logical_event.motion.x, &logical_event.motion.y);
  else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN || event->type == SDL_EVENT_MOUSE_BUTTON_UP)
    SDL_RenderCoordinatesFromWindow(renderer, event->button.x, event->button.y,
                                    &logical_event.button.x, &logical_event.button.y);
  ImGui_ImplSDL3_ProcessEvent(&logical_event);
  return 1;
}

/* Scripted input (SHANDALAR_DEBUG_INPUT) moves this pointer instead of the
 * real cursor; see sdl_main.c. */
static bool g_debug_mouse_active;
static float g_debug_mouse_x;
static float g_debug_mouse_y;

extern "C" void shandalar_win32_imgui_set_debug_mouse(float logical_x, float logical_y)
{
  g_debug_mouse_active = true;
  g_debug_mouse_x = logical_x;
  g_debug_mouse_y = logical_y;
}

#ifdef SHANDALAR_MOBILE
/* A finger dragging a menu or a scrolling list moves it without pressing a
 * button, so it cannot choose anything or close the menu, however quick. */
static ImGuiID g_finger_window;
static float g_finger_scroll;

extern "C" int shandalar_win32_imgui_finger_drag_begin(float x, float y, int vertical)
{
  if (!ImGui::GetCurrentContext()) return 0;
  ImGuiWindow *window = nullptr;
  ImGui::FindHoveredWindowEx(ImVec2(x, y), false, &window, nullptr);
  while (window) {
    const bool menu = (window->Flags & (ImGuiWindowFlags_Popup | ImGuiWindowFlags_ChildMenu)) != 0;
    /* Not the layer the controls are drawn on, whatever hangs off its edge. */
    const bool inner = menu || (window->Flags & ImGuiWindowFlags_ChildWindow) != 0;
    const bool scrolls = inner && window->ScrollMax.y > 0.0f;
    /* The scroll bar is dragged as with a mouse. */
    if (scrolls && x >= window->Pos.x + window->Size.x - kClassicScrollbar)
      return 0;
    /* A menu takes every drag; a list leaves sideways ones to its sliders. */
    if (menu || (scrolls && vertical)) {
      g_finger_window = window->ID;
      g_finger_scroll = window->Scroll.y;
      /* Nothing stays highlighted, and no submenu opens, as the rows pass. */
      shandalar_win32_imgui_set_debug_mouse(-FLT_MAX, -FLT_MAX);
      return 1;
    }
    window = (window->Flags & ImGuiWindowFlags_ChildWindow) ? window->ParentWindow : nullptr;
  }
  return 0;
}

extern "C" int shandalar_win32_imgui_finger_drag_by(float dy)
{
  if (!ImGui::GetCurrentContext()) return 0;
  ImGuiWindow *window = ImGui::FindWindowByID(g_finger_window);
  if (!window || !window->WasActive) return 0;
  const float position = SDL_clamp(g_finger_scroll - dy, 0.0f, window->ScrollMax.y);
  if (position == g_finger_scroll) return 0;
  g_finger_scroll = position;
  ImGui::SetScrollY(window, position);
  return 1;
}
#endif

extern "C" void shandalar_win32_imgui_set_classic_controls(int enabled)
{
  g_classic_controls = enabled != 0;
}

extern "C" int shandalar_win32_imgui_combo_list_open(void)
{
  return g_combo_list_open ? 1 : 0;
}

extern "C" void shandalar_win32_imgui_begin_frame(void)
{
  shandalar_win32_imgui_begin_logical_frame(0, 0);
}

extern "C" void shandalar_win32_imgui_begin_logical_frame(int width, int height)
{
  float window_x;
  float window_y;
  float logical_x;
  float logical_y;
  if (!ImGui::GetCurrentContext()) return;
  g_combo_list_open = false;
  load_pending_fonts();
  ImGui_ImplSDLRenderer3_NewFrame();
  ImGui_ImplSDL3_NewFrame();
  if (width > 0 && height > 0) {
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  } else {
    RECT rect = {};
    GetClientRect(GetDesktopWindow(), &rect);
    width = rect.right;
    height = rect.bottom;
  }
  ImGui::GetIO().DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
  /* SDL's logical presentation already maps the game's pixels to the
   * screen's; on a dense screen the backend would scale everything again. */
  ImGui::GetIO().DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
  SDL_GetMouseState(&window_x, &window_y);
  if (g_debug_mouse_active)
    ImGui::GetIO().AddMousePosEvent(g_debug_mouse_x, g_debug_mouse_y);
  else if (SDL_RenderCoordinatesFromWindow(g_renderer, window_x, window_y,
                                           &logical_x, &logical_y))
    ImGui::GetIO().AddMousePosEvent(logical_x, logical_y);
  ImGui::NewFrame();
}

extern "C" void shandalar_win32_imgui_present(SDL_Renderer *renderer)
{
  if (!renderer || !ImGui::GetCurrentContext())
    return;
  shandalar_win32_sdl_compositor_update();
  ImDrawList *draw_list = ImGui::GetBackgroundDrawList();
  HWND desktop = GetDesktopWindow();
  HWND window = shandalar_win32_linked_window(desktop, GW_CHILD);
  if (window)
    window = shandalar_win32_linked_window(window, GW_HWNDLAST);
  for (; window; window = shandalar_win32_linked_window(window, GW_HWNDPREV))
    draw_window_tree(renderer, window, draw_list);
  draw_popups_of_hidden_owners(renderer, desktop, draw_list);
  draw_controls();
  if (g_overlay_draw)
    g_overlay_draw();
}

extern "C" void shandalar_win32_imgui_render(SDL_Renderer *renderer)
{
  if (!ImGui::GetCurrentContext()) return;
  ImGui::Render();
  ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
}

extern "C" void shandalar_win32_imgui_shutdown(void)
{
  shandalar_win32_sdl_compositor_shutdown();
  if (ImGui::GetCurrentContext()) {
    if (ImGui::GetIO().BackendRendererUserData)
      ImGui_ImplSDLRenderer3_Shutdown();
    if (ImGui::GetIO().BackendPlatformUserData)
      ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
  }
  g_renderer = nullptr;
  for (DialogFont &candidate : g_dialog_fonts)
    candidate.font = nullptr;
  g_cached_fonts.clear();
  g_pending_fonts.clear();
  g_territory_menu_windows[0] = nullptr;
  g_territory_menu_windows[1] = nullptr;
  g_listbox_drag_candidate = nullptr;
  g_listbox_drag_target = nullptr;
}

extern "C" void shandalar_win32_imgui_set_menu_sprite(
    const void *encoded_sprite, const unsigned char *palette_bgra)
{
  const EncodedImage *sprite = static_cast<const EncodedImage *>(encoded_sprite);
  const unsigned char *span;
  int row;

  g_shared_menu_sprite_width = 0;
  g_shared_menu_sprite_height = 0;
  if (!sprite || !palette_bgra || sprite->width <= 0 || sprite->height <= 0 ||
      sprite->width > 64 || sprite->height > 64)
    return;

  SDL_memset(g_shared_menu_sprite_pixels, 0,
             sizeof(g_shared_menu_sprite_pixels));
  span = sprite->spans;
  for (row = 0; row < sprite->row_count; ++row) {
    const int y = sprite->first_row + row;
    int offset = *span++;
    int length;
    int x;
    if (offset == 0xff)
      continue;
    length = *span++;
    if (length == 0xfe)
      length = *span++;
    for (x = 0; x < length; ++x) {
      const unsigned int palette_index = span[x];
      if (palette_index != 0 && y >= 0 && y < sprite->height &&
          offset + x >= 0 && offset + x < sprite->width) {
        const unsigned char *color = palette_bgra + palette_index * 4;
        g_shared_menu_sprite_pixels[y * sprite->width + offset + x] =
            IM_COL32(color[2], color[1], color[0], 255);
      }
    }
    span += length;
  }
  g_shared_menu_sprite_width = sprite->width;
  g_shared_menu_sprite_height = sprite->height;
}

extern "C" void shandalar_win32_imgui_register_territory_menu(HWND territory)
{
  int index;
  if (!territory)
    return;
  for (index = 0; index < 2; ++index) {
    if (g_territory_menu_windows[index] == territory)
      return;
  }
  for (index = 0; index < 2; ++index) {
    if (!g_territory_menu_windows[index] ||
        !IsWindow(g_territory_menu_windows[index])) {
      g_territory_menu_windows[index] = territory;
      return;
    }
  }
}

extern "C" void shandalar_win32_imgui_unregister_territory_menu(HWND territory)
{
  for (int index = 0; index < 2; ++index) {
    if (g_territory_menu_windows[index] == territory)
      g_territory_menu_windows[index] = nullptr;
  }
}

extern "C" void shandalar_win32_imgui_set_overlay(void (*draw)(void))
{
  g_overlay_draw = draw;
}

extern "C" void shandalar_win32_imgui_set_settings_action(void (*open)(void))
{
  g_settings_action = open;
}

/* For the host's own screens. A font is ready from the frame after its first
 * request; until then, NULL. */
ImFont *shandalar_win32_imgui_font(const char *file, int pixel_size)
{
  return cached_font(file, pixel_size);
}

bool shandalar_win32_imgui_touch_scroll(void)
{
  return touch_scroll();
}
