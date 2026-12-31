#include "ui_theme.h"

#include <SDL3/SDL.h>

#include <stdarg.h>

ImFont *shandalar_win32_imgui_font(const char *file, int pixel_size);

namespace ui {

const Colours colour = {
    IM_COL32(4, 8, 18, 175),     /* backdrop */
    IM_COL32(20, 27, 46, 250),   /* panel */
    IM_COL32(107, 134, 166, 255),/* panel_edge */
    IM_COL32(14, 19, 34, 255),   /* sidebar */
    IM_COL32(43, 57, 94, 255),   /* selected */
    IM_COL32(30, 40, 66, 255),   /* hovered */
    IM_COL32(221, 184, 96, 255), /* accent */
    IM_COL32(240, 206, 120, 255),/* accent_bright */
    IM_COL32(28, 24, 14, 255),   /* on_accent */
    IM_COL32(232, 236, 242, 255),/* text */
    IM_COL32(158, 174, 196, 255),/* muted */
    IM_COL32(240, 169, 90, 255), /* warning */
    IM_COL32(60, 76, 108, 160),  /* divider */
    IM_COL32(36, 48, 80, 255),   /* control */
    IM_COL32(52, 68, 108, 255),  /* control_hover */
    IM_COL32(86, 156, 112, 255), /* on */
    IM_COL32(64, 74, 96, 255),   /* off */
};

Fonts font;

void request_fonts(void)
{
  font.title = shandalar_win32_imgui_font("TT0127M_.TTF", 36);
  font.label = shandalar_win32_imgui_font("TT0300M_.TTF", 27);
  font.help = shandalar_win32_imgui_font("TT0298M_.TTF", 22);
  font.nav = shandalar_win32_imgui_font("TT0300M_.TTF", 27);
  font.small = shandalar_win32_imgui_font("TT0298M_.TTF", 20);
}

void push(ImFont *chosen)
{
  ImGui::PushFont(chosen ? chosen : ImGui::GetIO().Fonts->Fonts[0]);
}

/* -- Surfaces -- */

void side_column(ImDrawList *draw, ImVec2 min, ImVec2 max, ImDrawFlags corners)
{
  draw->AddRectFilled(min, max, colour.sidebar, 14.0f, corners);
}

void surface(ImDrawList *draw, ImVec2 min, ImVec2 max, ImU32 fill, float rounding)
{
  draw->AddRectFilled(min, max, fill, rounding);
}

void sheet(ImDrawList *draw, ImVec2 min, ImVec2 max)
{
  draw->AddRectFilled(ImVec2(min.x + 2, min.y + 4), ImVec2(max.x + 2, max.y + 4),
                      IM_COL32(0, 0, 0, 120), 14.0f);
  draw->AddRectFilled(min, max, colour.panel, 14.0f);
  draw->AddRect(min, max, colour.panel_edge, 14.0f, 0, 1.5f);
}

Screen begin_screen(const char *id, const char *title, bool focus)
{
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  Screen screen;
  screen.min = ImVec2(kMargin, kMargin);
  screen.max = ImVec2(display.x - kMargin, display.y - kMargin);

  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(display);
  if (focus)
    ImGui::SetNextWindowFocus();
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::Begin(id, nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoScrollWithMouse);
  screen.draw = ImGui::GetWindowDrawList();
  screen.draw->AddRectFilled(ImVec2(0, 0), display, colour.backdrop);
  sheet(screen.draw, screen.min, screen.max);
  screen.draw->AddLine(ImVec2(screen.min.x, screen.min.y + kHeader),
                       ImVec2(screen.max.x, screen.min.y + kHeader), colour.panel_edge, 1.0f);
  push(font.title);
  screen.draw->AddText(ImVec2(screen.min.x + 28.0f,
                              screen.min.y + (kHeader - ImGui::GetFontSize()) * 0.5f),
                       colour.accent, title);
  ImGui::PopFont();
  return screen;
}

void end_screen(void)
{
  ImGui::End();
  ImGui::PopStyleVar(2);
}

void divider(void)
{
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImGui::GetWindowDrawList()->AddLine(ImVec2(at.x, at.y + 12.0f),
                                      ImVec2(at.x + ImGui::GetContentRegionAvail().x, at.y + 12.0f),
                                      colour.divider, 1.0f);
  ImGui::Dummy(ImVec2(0, 24.0f));
}

/* -- Controls -- */

bool button(const char *label, float width, ButtonKind kind, float height)
{
  const char *hidden = SDL_strstr(label, "##");
  const char *end = hidden ? hidden : label + SDL_strlen(label);
  push(font.label);
  const ImVec2 text_size = ImGui::CalcTextSize(label, end);
  const ImVec2 size(width > 0.0f ? width : text_size.x + 48.0f, height);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const bool pressed = ImGui::InvisibleButton(label, size);
  const bool held = ImGui::IsItemActive();
  const bool hovered = ImGui::IsItemHovered();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  const ImVec2 far_corner(at.x + size.x, at.y + size.y);
  const ImU32 fill = kind == kMain ? colour.accent
                     : kind == kQuiet ? (hovered ? colour.hovered : 0)
                     : hovered ? colour.control_hover : colour.control;
  if (fill)
    surface(draw, at, far_corner, fill);
  if (held)
    surface(draw, at, far_corner, IM_COL32(0, 0, 0, 60));
  draw->AddText(ImVec2(at.x + (size.x - text_size.x) * 0.5f, at.y + (size.y - text_size.y) * 0.5f),
                kind == kMain ? colour.on_accent : kind == kQuiet ? colour.accent : colour.text,
                label, end);
  ImGui::PopFont();
  return pressed;
}

bool toggle(const char *id, bool *on)
{
  const ImVec2 size(96.0f, kHeight);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  const bool pressed = ImGui::InvisibleButton(id, size);
  if (pressed)
    *on = !*on;
  const float radius = size.y * 0.5f;
  surface(draw, at, ImVec2(at.x + size.x, at.y + size.y), *on ? colour.on : colour.off, radius);
  const float knob_x = *on ? at.x + size.x - radius : at.x + radius;
  draw->AddCircleFilled(ImVec2(knob_x, at.y + radius + 1.5f), radius - 5.0f, IM_COL32(0, 0, 0, 70));
  draw->AddCircleFilled(ImVec2(knob_x, at.y + radius), radius - 6.0f, IM_COL32(240, 242, 246, 255));
  return pressed;
}

bool segmented(const char *id, const char *const *labels, int count, int *selected, float width)
{
  push(font.small);
  float widths[8] = {0};
  float total = 0.0f;
  count = SDL_min(count, 8);
  for (int i = 0; i < count; ++i) {
    widths[i] = width > 0.0f ? width / count : ImGui::CalcTextSize(labels[i]).x + 34.0f;
    total += widths[i];
  }
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  bool changed = false;
  float x = at.x;
  surface(draw, at, ImVec2(at.x + total, at.y + kHeight), colour.control);
  ImGui::PushID(id);
  for (int i = 0; i < count; ++i) {
    const ImVec2 cell(x, at.y);
    ImGui::SetCursorScreenPos(cell);
    ImGui::PushID(i);
    if (ImGui::InvisibleButton("##segment", ImVec2(widths[i], kHeight)) && *selected != i) {
      *selected = i;
      changed = true;
    }
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();
    const bool chosen = *selected == i;
    if (chosen || hovered)
      surface(draw, ImVec2(cell.x + 3, cell.y + 3),
              ImVec2(cell.x + widths[i] - 3, cell.y + kHeight - 3),
              chosen ? colour.accent : colour.control_hover, 8.0f);
    const ImVec2 size = ImGui::CalcTextSize(labels[i]);
    draw->AddText(ImVec2(cell.x + (widths[i] - size.x) * 0.5f, cell.y + (kHeight - size.y) * 0.5f),
                  chosen ? colour.on_accent : colour.text, labels[i]);
    x += widths[i];
  }
  ImGui::PopID();
  ImGui::PopFont();
  ImGui::SetCursorScreenPos(at);
  ImGui::Dummy(ImVec2(total, kHeight));
  return changed;
}

/* A finger drags the content (not from a control: sliders drag themselves),
 * and it glides on when it lets go. */
void finger_scroll(void)
{
  ImGuiStorage *state = ImGui::GetStateStorage();
  const ImGuiID dragging_key = ImGui::GetID("##dragging");
  const ImGuiID velocity_key = ImGui::GetID("##velocity");
  bool dragging = state->GetBool(dragging_key);
  float velocity = state->GetFloat(velocity_key);
  const ImGuiIO &io = ImGui::GetIO();
  if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
    dragging = ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered();
    velocity = 0.0f;
  }
  if (dragging && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
    ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
    if (io.DeltaTime > 0.0f)
      velocity += (-io.MouseDelta.y / io.DeltaTime - velocity) * 0.4f;
  } else {
    dragging = false;
    if (SDL_fabsf(velocity) > 20.0f) {
      ImGui::SetScrollY(ImGui::GetScrollY() + velocity * io.DeltaTime);
      velocity *= SDL_expf(-4.0f * io.DeltaTime);
    } else {
      velocity = 0.0f;
    }
  }
  if (io.MouseWheel != 0.0f)
    velocity = 0.0f;
  state->SetBool(dragging_key, dragging);
  state->SetFloat(velocity_key, velocity);
}

void begin_scroll(const char *id, ImVec2 size, ImVec2 padding)
{
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
  ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 10.0f);
  ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, colour.selected);
  ImGui::BeginChild(id, size, ImGuiChildFlags_AlwaysUseWindowPadding);
  finger_scroll();
}

void end_scroll(void)
{
  ImGui::EndChild();
  ImGui::PopStyleColor(3);
  ImGui::PopStyleVar(2);
}

void text(ImFont *chosen, ImU32 color, const char *format, ...)
{
  va_list arguments;
  push(chosen);
  ImGui::PushStyleColor(ImGuiCol_Text, color);
  ImGui::PushTextWrapPos(0.0f);
  va_start(arguments, format);
  ImGui::TextV(format, arguments);
  va_end(arguments);
  ImGui::PopTextWrapPos();
  ImGui::PopStyleColor();
  ImGui::PopFont();
}

} // namespace ui
