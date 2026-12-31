// Play online: the Duel Opponent screen's Host and Join buttons open the screen
// for each, and a box says what a duel is waiting for. The match itself is
// started by that screen (magic_shell_dialog_multi_duel.c).
#include <string>

#include <SDL3/SDL.h>

#include "magic/src/online_room.h"
#include "online_ui.h"
#include "platform/winuser_compat.h"
#include "platform/winuser_sdl_compositor.h"
#include "ui_theme.h"

extern "C" HWND shell_online_page(void); // magic_shell_dialog_multi_duel.c

namespace {

struct {
  bool open;
  bool holds_input;
  int tab; // 0 host, 1 join
  char mine[ONLINE_ROOM_CODE + 1];
  std::string typed;
  std::string dropped; // a duel this device joined and never saw the end of
  Uint64 copied_until; // the Copy button says so until then
  Uint64 look_again;   // when to read `dropped` from the device again
  bool editing_relay;
  bool relay_refused;  // what was entered is not an address
  char relay[256];     // the field
} g;

// ABCD-EFGH: easier to read out and to check.
std::string grouped(const std::string &code)
{
  return code.size() > ONLINE_ROOM_CODE / 2
             ? code.substr(0, ONLINE_ROOM_CODE / 2) + "-" + code.substr(ONLINE_ROOM_CODE / 2)
             : code;
}

void hold_input(bool hold)
{
  if (g.holds_input == hold)
    return;
  g.holds_input = hold;
  shandalar_win32_set_overlay_input(hold ? 1 : 0);
}

// The address without its "wss://", as it is shown and typed.
std::string relay_name(void)
{
  const std::string url = online_room_relay();
  return url.rfind("wss://", 0) == 0 ? url.substr(6) : url;
}

void edit_relay(void)
{
  SDL_strlcpy(g.relay, relay_name().c_str(), sizeof(g.relay));
  g.relay_refused = false;
  g.editing_relay = true;
}

void close_screen(void)
{
  g.open = false;
  hold_input(false);
}

// Keeps what of the text can be part of a code.
void type(const char *text)
{
  for (; *text && g.typed.size() < ONLINE_ROOM_CODE; ++text) {
    const char letter = (char)SDL_toupper((unsigned char)*text);
    if (SDL_strchr(online_room_letters, letter))
      g.typed += letter;
  }
}

// The code in a pasted message, such as "my code is ABCD-EFGH": eight of its
// characters on their own, with or without the dash. "" if there is none.
std::string code_in(const char *text)
{
  const auto letter = [](char c) {
    return c && SDL_strchr(online_room_letters, (char)SDL_toupper((unsigned char)c));
  };
  const int half = ONLINE_ROOM_CODE / 2;
  for (const char *at = text; *at; ++at) {
    if (at != text && (SDL_isalnum((unsigned char)at[-1]) || at[-1] == '-'))
      continue;
    std::string code;
    const char *next = at;
    while ((int)code.size() < ONLINE_ROOM_CODE && letter(*next)) {
      code += (char)SDL_toupper((unsigned char)*next++);
      if ((int)code.size() == half && *next == '-')
        ++next;
    }
    if ((int)code.size() == ONLINE_ROOM_CODE && !SDL_isalnum((unsigned char)*next))
      return code;
  }
  return "";
}

void start_match(void)
{
  HWND page = shell_online_page();
  close_screen();
  // Queued: the match must not run inside the frame being drawn.
  if (page)
    PostMessageA(page, WM_COMMAND, 0x7e1, 0); // SHELL_ONLINE_START
  else
    online_room_leave();
}

void line(ImFont *font, ImU32 color, float left, const char *text)
{
  ImGui::SetCursorPosX(left);
  ui::text(font, color, "%s", text);
}

void host_tab(float left, float width)
{
  line(ui::font.label, ui::colour.muted, left, "Your room code");
  line(ui::font.title, ui::colour.accent, left, grouped(g.mine).c_str());
  ImGui::SetCursorPosX(left);
  if (ui::button(SDL_GetTicks() < g.copied_until ? "Copied##copy" : "Copy code##copy", 200.0f)) {
    SDL_SetClipboardText(grouped(g.mine).c_str());
    g.copied_until = SDL_GetTicks() + 2000;
  }
  ui::divider();
  line(ui::font.help, ui::colour.text, left, "1. Send the code to your friend.");
  line(ui::font.help, ui::colour.text, left, "2. Press Host duel, then ask them to join.");
  line(ui::font.help, ui::colour.muted, left,
       "You each play your own deck, chosen on the Duel Opponent screen.");
  ImGui::Dummy(ImVec2(0, 8));
  ImGui::SetCursorPosX(left);
  if (ui::button("Host duel", width, ui::kMain))
    start_match();
}

void join_tab(float left, float width)
{
  const int columns = 8;
  const float gap = 6.0f;
  const float key = (width - gap * (columns - 1)) / columns;
  std::string shown = g.typed + std::string(ONLINE_ROOM_CODE - g.typed.size(), '_');

  if (!g.dropped.empty()) {
    const std::string label = "Rejoin " + grouped(g.dropped);
    ImGui::SetCursorPosX(left);
    if (ui::button(label.c_str(), width, ui::kMain)) {
      online_room_join(g.dropped.c_str());
      start_match();
    }
    ui::divider();
  }
  line(ui::font.label, ui::colour.muted, left, "Your friend's room code");
  line(ui::font.title, ui::colour.accent, left, grouped(shown).c_str());
  for (int i = 0; online_room_letters[i]; ++i) {
    const char label[] = {online_room_letters[i], '#', '#', 'k', '\0'};
    if (i % columns)
      ImGui::SameLine(0.0f, gap);
    else
      ImGui::SetCursorPosX(left);
    if (ui::button(label, key))
      type(std::string(1, online_room_letters[i]).c_str());
  }
  const float third = (width - gap * 2) / 3;
  ImGui::SetCursorPosX(left);
  if (ui::button("Delete", third) && !g.typed.empty())
    g.typed.pop_back();
  ImGui::SameLine(0.0f, gap);
  if (ui::button("Paste", third)) {
    char *clipboard = SDL_GetClipboardText();
    const std::string code = clipboard ? code_in(clipboard) : "";
    if (!code.empty())
      g.typed = code;
    SDL_free(clipboard);
  }
  ImGui::SameLine(0.0f, gap);
  const bool complete = g.typed.size() == ONLINE_ROOM_CODE;
  if (ui::button("Join duel", third, complete ? ui::kMain : ui::kQuiet) && complete) {
    online_room_join(g.typed.c_str());
    start_match();
  }
}

// Asked for once; the device keeps it. Near the top, above a phone's keyboard.
void relay_editor(float left, float width)
{
  line(ui::font.label, ui::colour.muted, left, "Relay address");
  ImGui::SetCursorPosX(left);
  ui::push(ui::font.label);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                      ImVec2(14.0f, (ui::kHeight - ImGui::GetFontSize()) * 0.5f));
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.0f);
  ImGui::PushStyleColor(ImGuiCol_FrameBg, ui::colour.control);
  ImGui::PushStyleColor(ImGuiCol_Text, ui::colour.text);
  ImGui::SetNextItemWidth(width);
  ImGui::InputTextWithHint("##relay", "name.example.workers.dev", g.relay, sizeof(g.relay));
  ImGui::PopStyleColor(2);
  ImGui::PopStyleVar(2);
  ImGui::PopFont();

  const bool saved = online_room_relay()[0] != '\0';
  const float gap = 6.0f;
  const float part = (width - gap * 2) / 3;
  ImGui::SetCursorPosX(left);
  if (ui::button("Paste##relay", part)) {
    char *clipboard = SDL_GetClipboardText();
    if (clipboard && *clipboard) {
      SDL_strlcpy(g.relay, clipboard, sizeof(g.relay));
      g.relay_refused = false;
    }
    SDL_free(clipboard);
  }
  ImGui::SameLine(0.0f, gap);
  if (ui::button("Save##relay", part, ui::kMain)) {
    g.relay_refused = !online_room_set_relay(g.relay);
    g.editing_relay = g.relay_refused;
  }
  if (saved) {
    ImGui::SameLine(0.0f, gap);
    if (ui::button("Cancel##relay", part))
      g.editing_relay = false;
  }
  ImGui::Dummy(ImVec2(0, 8));
  line(ui::font.help, g.relay_refused ? ui::colour.warning : ui::colour.muted, left,
       g.relay_refused ? "That is not a relay address."
                       : "Both players use the same one. This device remembers it.");
}

void draw_screen(void)
{
  const ui::Screen frame = ui::begin_screen("##online", "Play online", false);
  const float width = SDL_min(560.0f, frame.max.x - frame.min.x - 48.0f);

  ImGui::SetCursorScreenPos(ImVec2(frame.max.x - 180.0f,
                                   frame.min.y + (ui::kHeader - ui::kHeight) * 0.5f));
  const bool back = ui::button("Back", 160.0f);

  ImGui::SetCursorScreenPos(ImVec2(frame.min.x, frame.min.y + ui::kHeader + 1.0f));
  ui::begin_scroll("##online-body",
                   ImVec2(frame.max.x - frame.min.x, frame.max.y - frame.min.y - ui::kHeader - 2.0f),
                   ImVec2(0, 12));
  const float left = (frame.max.x - frame.min.x - width) * 0.5f;
  // Without a relay there is nothing else to do here yet.
  if (!g.editing_relay && !online_room_relay()[0])
    edit_relay();
  const bool editing = g.editing_relay;
  if (editing) {
    relay_editor(left, width);
  } else {
    static const char *const tabs[] = {"Host", "Join"};
    ImGui::SetCursorPosX(left);
    ui::segmented("##online-tab", tabs, 2, &g.tab, width);
    ImGui::Dummy(ImVec2(0, 8));
    if (g.tab == 0) {
      online_room_host(g.mine); // chosen by the time Host duel is pressed
      host_tab(left, width);
    } else {
      join_tab(left, width);
    }
    ui::divider();
    line(ui::font.help, ui::colour.muted, left, ("Relay: " + relay_name()).c_str());
    ImGui::SetCursorPosX(left);
    if (ui::button("Change relay", 220.0f, ui::kQuiet))
      edit_relay();
  }
  ui::end_scroll();
  ui::end_screen();

  if (back) {
    online_room_leave();
    close_screen();
  } else if (g.open && g.tab == 0) {
    online_room_host(g.mine);
  } else if (g.open) {
    online_room_leave();
  }
}

void draw_waiting(int what)
{
  struct Box {
    const char *title, *help, *button;
  };
  // In the order of online_room.h.
  static const Box boxes[] = {
      {"Waiting for your friend", "They choose Join and type this code.", "Play the computer instead"},
      {"Waiting for the host", "If this takes long, check the code with them.", "Leave"},
      {"Your friend lost the connection", "Waiting. If their game closed, they join again.",
       "Let the computer play on"},
      {"Still waiting for your friend", "If their game closed, they can join again.",
       "Let the computer play on"},
      {"Reconnecting", "Check this device's connection.", "Leave"},
      {"The host lost the connection", "Waiting for them to come back.", "Leave"},
  };
  const Box &box = boxes[what - 1];
  const bool can_keep = what == ONLINE_FRIEND_SLOW;
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  const ImVec2 size(SDL_min(520.0f, display.x - 32.0f), can_keep ? 270.0f + ui::kHeight : 270.0f);
  const ImVec2 at((display.x - size.x) * 0.5f, (display.y - size.y) * 0.5f);
  ImGui::SetNextWindowPos(at);
  ImGui::SetNextWindowSize(size);
  ImGui::SetNextWindowFocus();
  ImGui::Begin("##online-waiting", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
  ui::sheet(ImGui::GetWindowDrawList(), at, ImVec2(at.x + size.x, at.y + size.y));
  const float left = 24.0f;
  ImGui::SetCursorPosY(20.0f);
  line(ui::font.label, ui::colour.text, left, box.title);
  line(ui::font.title, ui::colour.accent, left, grouped(online_room_code()).c_str());
  line(ui::font.help, ui::colour.muted, left, box.help);
  ImGui::Dummy(ImVec2(0, 12));
  if (can_keep) {
    ImGui::SetCursorPosX(left);
    if (ui::button("Keep waiting", size.x - left * 2, ui::kMain))
      online_room_keep_waiting();
  }
  ImGui::SetCursorPosX(left);
  if (ui::button(box.button, size.x - left * 2))
    online_room_stop_waiting();
  ImGui::End();
}

void open_screen(int tab)
{
  if (!g.mine[0])
    online_room_new_code(g.mine); // the same until the game closes
  g.typed.clear();
  g.dropped = online_room_dropped_code();
  g.tab = tab;
  g.editing_relay = false;
  g.open = true;
  hold_input(true);
}

// On the Duel Opponent screen, under its deck list.
void draw_entry(void)
{
  HWND page = shell_online_page();
  if (!page || !IsWindowVisible(page) || shandalar_win32_active_dialog() ||
      shandalar_win32_active_popup(nullptr, nullptr, nullptr))
    return;
  const HWND decks = GetDlgItem(page, 0x723);
  RECT list = {};
  RECT options = {};
  if (!GetWindowRect(decks, &list) || !GetWindowRect(GetDlgItem(page, 0x72d), &options) ||
      list.right <= list.left || options.top <= list.top)
    return;
  // Only while the list is what shows there: the screen stays, unseen, under
  // a duel.
  const POINT spot = {(list.left + list.right) / 2, list.top + 8};
  if (WindowFromPoint(spot) != decks)
    return;

  // Placed between the list and Duel Options, however the screen is scaled.
  const float room = (float)(options.top - list.top);
  const float height = SDL_max(room * 0.29f, 40.0f);
  const float gap = 12.0f;
  const float width = (float)(list.right - list.left);
  // A file: not read every frame.
  if (SDL_GetTicks() >= g.look_again) {
    g.dropped = online_room_dropped_code();
    g.look_again = SDL_GetTicks() + 1000;
  }
  const std::string dropped = g.dropped;
  ImGui::SetNextWindowPos(ImVec2((float)list.left, list.top + room * 0.30f));
  ImGui::SetNextWindowSize(ImVec2(width, dropped.empty() ? height : height * 2.0f + 8.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::Begin("##online-entry", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoFocusOnAppearing);
  const bool host = ui::button("Host a duel", (width - gap) * 0.5f, ui::kMain, height);
  ImGui::SameLine(0.0f, gap);
  const bool join = ui::button("Join a duel", (width - gap) * 0.5f, ui::kMain, height);
  bool rejoin = false;
  if (!dropped.empty()) {
    const std::string label = "Rejoin " + grouped(dropped);
    ImGui::SetCursorScreenPos(ImVec2((float)list.left, list.top + room * 0.30f + height + 8.0f));
    rejoin = ui::button(label.c_str(), width, ui::kPlain, height);
  }
  ImGui::End();
  ImGui::PopStyleVar();
  if (rejoin) {
    online_room_join(dropped.c_str());
    start_match();
  } else if (host || join) {
    open_screen(join ? 1 : 0);
  }
}

bool draw(void)
{
  online_room_tick();
  const int waiting = online_room_waiting();
  if (waiting) {
    hold_input(true);
    draw_waiting(waiting);
    return true;
  }
  if (g.open) {
    draw_screen();
    return true;
  }
  hold_input(false);
  draw_entry();
  return false;
}

} // namespace

extern "C" void shandalar_online_ui_install(void)
{
  shandalar_settings_ui_set_online(draw);
}
