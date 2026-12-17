/* The settings screen: Manalink's config.txt values (and a few of the app's
 * own), chosen with taps instead of a text editor. What the player changes is
 * kept in the user settings (platform/user_settings.h), which win over
 * config.txt; "All settings" shows every value as text, like the file. */
#include "platform/file_io.h"
#include "platform/user_settings.h"
#include "platform/winuser_compat.h"
#include "platform/winuser_sdl_compositor.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <string>
#include <vector>

extern "C" {
extern HWND g_duel_window_hwnd;
void manalinkeh_reload_settings(void);
void manalinkeh_apply_setting_line(const char *line);
int shandalar_host_wide_duel_width(void);
void shandalar_host_apply_duel_screen(void);
void shandalar_win32_imgui_set_overlay(void (*draw)(void));
void shandalar_win32_imgui_set_settings_action(void (*open)(void));
void shandalar_settings_ui_install(void);
void shandalar_settings_duel_ended(void);
}
ImFont *shandalar_win32_imgui_font(const char *file, int pixel_size);

namespace {

/* ---- What can be set -------------------------------------------------------- */

enum Kind { kToggle, kChoice, kNumber, kCardSize };

struct Choice {
  const char *label;
  int value;
};

struct Item {
  const char *key;
  const char *label;
  const char *help;
  Kind kind;
  int fallback; /* when neither config.txt nor the player sets it */
  const Choice *choices;
  int choice_count;
  int minimum, maximum, step;
  bool live;      /* a duel in progress takes it at once */
  bool wide_only; /* only where a duel can be wider than the menus */
};

const Choice kCardSizes[] = {
    {"Small", -12}, {"Medium", -10}, {"Original", -8}, {"Large", -7}, {"Largest", -6}};
const Choice kManaBurn[] = {{"Off", 0}, {"Everyone", 1}, {"Only you", 2}};
const Choice kSkill[] = {{"Apprentice", 0}, {"Magician", 1}, {"Sorcerer", 2}, {"Wizard", 3}};

#define CHOICES(list) list, (int)(sizeof(list) / sizeof(list[0]))

const Item kDisplay[] = {
    {"SmallCardSize", "Card size",
     "Cards in your hand and on the board. Bigger cards are easier to read; fewer fit side by "
     "side.",
     kCardSize, -8, CHOICES(kCardSizes), 0, 0, 0, true, false},
    {"WideDuel", "Duels use the whole screen",
     "The board takes the screen's full width, with room for the hand beside your lands. The "
     "menus keep their size.",
     kToggle, 1, nullptr, 0, 0, 1, 1, true, true},
    {"HandSize", "Cards shown in the hand",
     "How many cards the hand shows at once; scroll it with the arrows for the rest.", kNumber, 8,
     nullptr, 0, 3, 15, 1, true, false},
    {"AttachEquipment", "Equipment hangs on its creature",
     "Like auras. Counters on the equipment itself are then harder to see.", kToggle, 0, nullptr,
     0, 0, 1, 1, false, false},
    {"AlphabetizeDeck", "Sort your deck by name", "Whenever you look through your deck.",
     kToggle, 0, nullptr, 0, 0, 1, 1, false, false},
};

const Item kPlay[] = {
    {"ManaBurn", "Mana burn", "Mana left unused at the end of a step deals damage to its owner.",
     kChoice, 0, CHOICES(kManaBurn), 0, 0, 0, false, false},
    {"SmartTarget", "Choose targets for me",
     "Picks a target by itself when it can. TargetsHuman.txt and TargetsAI.txt tune it.",
     kToggle, 0, nullptr, 0, 0, 1, 1, false, false},
    {"AutotapArtifacts", "Autotap artifacts",
     "Double-click autotapping also uses mana artifacts, after lands. Mark ones like Black Lotus "
     "\"don't autotap this\".",
     kToggle, 0, nullptr, 0, 0, 1, 1, false, false},
    {"AutotapCreatures", "Autotap creatures",
     "Double-click autotapping also uses mana creatures, after lands and artifacts.", kToggle, 0,
     nullptr, 0, 0, 1, 1, false, false},
    {"QuickStart", "Quick start", "No mulligans, and no choice to play or draw.", kToggle, 0,
     nullptr, 0, 0, 1, 1, false, false},
    {"CheckDeckLegality", "Check deck legality",
     "Warns you when your deck is not legal in any format.", kToggle, 0, nullptr, 0, 0, 1, 1,
     false, false},
    {"OldPWRules", "Old planeswalker rule",
     "The old planeswalker uniqueness rule instead of today's legend rule.", kToggle, 0, nullptr,
     0, 0, 1, 1, false, false},
    {"DuhMode", "Optional triggers are mandatory", "Not recommended.", kToggle, 0, nullptr, 0, 0,
     1, 1, false, false},
};

const Item kOpponent[] = {
    {"OpponentSkill", "Skill", "The original game's levels. Thinking time matters more.",
     kChoice, 3, CHOICES(kSkill), 0, 0, 0, false, false},
    {"AiDecisionTime", "Thinking time",
     "Lower is quicker, and somewhat weaker. The original game used 5405.", kNumber, 5405,
     nullptr, 0, 100, 10000, 100, false, false},
    {"AiUsesRulesEngine", "Uses Rules Engine abilities",
     "Lets the opponent activate the Rules Engine card's abilities too.", kToggle, 0, nullptr, 0,
     0, 1, 1, false, false},
    {"Archenemy", "Archenemy",
     "Unless their deck has a Vanguard avatar of its own, the opponent plays as an Archenemy.",
     kToggle, 0, nullptr, 0, 0, 1, 1, false, false},
};

const Item kTesting[] = {
    {"Debug", "Debug mode", "The game's debug features.", kToggle, 0, nullptr, 0, 0, 1, 1, false,
     false},
    {"UnlimitedMana", "Unlimited mana", "For both players.", kToggle, 0, nullptr, 0, 0, 1, 1,
     false, false},
    {"AutoHaste", "Every creature has haste", "", kToggle, 0, nullptr, 0, 0, 1, 1, false, false},
    {"AutoMill", "Start with 30 cards in each graveyard", "", kToggle, 0, nullptr, 0, 0, 1, 1,
     false, false},
    {"CrippleAI", "Opponent starts with no cards in hand", "", kToggle, 0, nullptr, 0, 0, 1, 1,
     false, false},
    {"VerifyHandCount", "Check hand counts",
     "The Rules Engine checks the number of cards in hand and fixes it with a popup. It has "
     "false alarms.",
     kToggle, 0, nullptr, 0, 0, 1, 1, false, false},
    {"ChallengeMode", "Challenge mode", "Turns all of the testing options off.", kToggle, 0,
     nullptr, 0, 0, 1, 1, false, false},
    {"RulesEngine", "Rules Engine", "Turning it off is not recommended.", kToggle, 1, nullptr, 0,
     0, 1, 1, false, false},
};

struct Page {
  const char *name;
  const Item *items;
  int count;
};

const Page kPages[] = {
    {"Display", kDisplay, (int)(sizeof(kDisplay) / sizeof(kDisplay[0]))},
    {"Play", kPlay, (int)(sizeof(kPlay) / sizeof(kPlay[0]))},
    {"Opponent", kOpponent, (int)(sizeof(kOpponent) / sizeof(kOpponent[0]))},
    {"Testing", kTesting, (int)(sizeof(kTesting) / sizeof(kTesting[0]))},
    {"All settings", nullptr, 0},
};
const int kPageCount = (int)(sizeof(kPages) / sizeof(kPages[0]));

const Item *find_item(const char *key)
{
  for (const Page &page : kPages)
    for (int i = 0; i < page.count; ++i)
      if (SDL_strcasecmp(page.items[i].key, key) == 0)
        return &page.items[i];
  return nullptr;
}

/* ---- config.txt, as the game ships it ------------------------------------ */

struct FileEntry {
  std::string key;
  std::string value;
  std::string comment;
};

std::vector<FileEntry> g_file;

std::string trim(const std::string &text)
{
  size_t start = 0;
  size_t end = text.size();
  while (start < end && SDL_isspace((unsigned char)text[start]))
    ++start;
  while (end > start && SDL_isspace((unsigned char)text[end - 1]))
    --end;
  return text.substr(start, end - start);
}

void read_config_file(void)
{
  char buffer[400];
  std::string comment;
  SDL_IOStream *file = shandalar_open_file_io("config.txt", "r");
  g_file.clear();
  if (!file)
    return;
  while (shandalar_io_gets(buffer, sizeof(buffer), file)) {
    const std::string line = trim(buffer);
    if (line.empty()) {
      comment.clear();
    } else if (line[0] == '/') {
      size_t start = 0;
      while (start < line.size() && line[start] == '/')
        ++start;
      const std::string text = trim(line.substr(start));
      if (!comment.empty())
        comment += text.empty() ? "\n" : " ";
      comment += text;
    } else {
      const size_t colon = line.find(':');
      if (colon != std::string::npos)
        g_file.push_back({trim(line.substr(0, colon)), trim(line.substr(colon + 1)), comment});
      comment.clear();
    }
  }
  shandalar_io_close(file);
}

const FileEntry *file_entry(const char *key)
{
  for (const FileEntry &entry : g_file)
    if (SDL_strcasecmp(entry.key.c_str(), key) == 0)
      return &entry;
  return nullptr;
}

/* What the game will use: the player's choice, config.txt, or the default. */
std::string base_value(const char *key)
{
  const FileEntry *entry = file_entry(key);
  const Item *item = find_item(key);
  if (entry)
    return entry->value;
  return item ? std::to_string(item->fallback) : std::string();
}

std::string value_of(const char *key)
{
  const char *chosen = shandalar_user_setting(key);
  return chosen ? std::string(chosen) : base_value(key);
}

int int_of(const char *key)
{
  return SDL_atoi(value_of(key).c_str());
}

/* The same as config.txt is no choice: config.txt goes on deciding. */
void choose(const char *key, const std::string &value)
{
  shandalar_user_setting_set(key, value == base_value(key) ? nullptr : value.c_str());
}

/* ---- The screen's state ---------------------------------------------------- */

struct {
  bool open;
  int page;
  std::vector<std::pair<std::string, std::string>> before; /* values when opened */
  std::vector<std::string> all_keys;                       /* for "All settings" */
  bool reload_after_duel;
  bool just_opened;
  std::string note;
  char edit_buffer[256];
  std::string editing;
} g;

bool in_duel(void)
{
  return g_duel_window_hwnd && IsWindow(g_duel_window_hwnd);
}

void collect_keys(void)
{
  g.all_keys.clear();
  auto add = [](const std::string &key) {
    for (const std::string &known : g.all_keys)
      if (SDL_strcasecmp(known.c_str(), key.c_str()) == 0)
        return;
    g.all_keys.push_back(key);
  };
  for (const FileEntry &entry : g_file)
    add(entry.key);
  for (const Page &page : kPages)
    for (int i = 0; i < page.count; ++i)
      if (!page.items[i].wide_only)
        add(page.items[i].key);
  for (int i = 0; i < shandalar_user_settings_count(); ++i)
    add(shandalar_user_settings_key(i));
}

void open_settings(void)
{
  read_config_file();
  collect_keys();
  g.before.clear();
  for (const std::string &key : g.all_keys)
    g.before.push_back({key, value_of(key.c_str())});
  if (shandalar_host_wide_duel_width())
    g.before.push_back({"WideDuel", value_of("WideDuel")});
  g.note.clear();
  g.editing.clear();
  g.open = true;
  g.just_opened = true;
  shandalar_win32_set_overlay_input(1);
}

void apply_and_close(void)
{
  bool layout = false;
  bool screen = false;
  bool later = false;
  shandalar_user_settings_save();
  for (const auto &entry : g.before) {
    const std::string now = value_of(entry.first.c_str());
    if (now == entry.second)
      continue;
    const Item *item = find_item(entry.first.c_str());
    if (!in_duel())
      continue;
    if (item && item->wide_only) {
      screen = true;
    } else if (item && item->live) {
      manalinkeh_apply_setting_line((entry.first + ":" + now).c_str());
      layout = true;
    } else {
      later = true;
    }
  }
  if (!in_duel()) {
    manalinkeh_reload_settings();
  } else {
    if (screen)
      shandalar_host_apply_duel_screen(); /* lays the duel out again too */
    else if (layout) {
      RECT rect = {};
      GetClientRect(g_duel_window_hwnd, &rect);
      SendMessageA(g_duel_window_hwnd, WM_SIZE, SIZE_RESTORED,
                   MAKELPARAM(rect.right - rect.left, rect.bottom - rect.top));
      InvalidateRect(g_duel_window_hwnd, nullptr, TRUE);
    }
    if (later)
      g.reload_after_duel = true;
  }
  g.open = false;
  shandalar_win32_set_overlay_input(0);
}

/* ---- Look ------------------------------------------------------------------ */

const ImU32 kBackdrop = IM_COL32(4, 8, 18, 175);
const ImU32 kPanel = IM_COL32(20, 27, 46, 250);
const ImU32 kPanelEdge = IM_COL32(107, 134, 166, 255);
const ImU32 kSidebar = IM_COL32(14, 19, 34, 255);
const ImU32 kSelected = IM_COL32(43, 57, 94, 255);
const ImU32 kGold = IM_COL32(221, 184, 96, 255);
const ImU32 kText = IM_COL32(232, 236, 242, 255);
const ImU32 kMuted = IM_COL32(158, 174, 196, 255);
const ImU32 kDivider = IM_COL32(60, 76, 108, 160);
const ImU32 kControl = IM_COL32(36, 48, 80, 255);
const ImU32 kControlHover = IM_COL32(52, 68, 108, 255);
const ImU32 kOn = IM_COL32(86, 156, 112, 255);
const ImU32 kOff = IM_COL32(64, 74, 96, 255);

struct Fonts {
  ImFont *title, *label, *help, *nav, *small;
} f;

void request_fonts(void)
{
  f.title = shandalar_win32_imgui_font("TT0127M_.TTF", 36);
  f.label = shandalar_win32_imgui_font("TT0300M_.TTF", 27);
  f.help = shandalar_win32_imgui_font("TT0298M_.TTF", 22);
  f.nav = shandalar_win32_imgui_font("TT0300M_.TTF", 27);
  f.small = shandalar_win32_imgui_font("TT0298M_.TTF", 20);
}

void push(ImFont *font)
{
  ImGui::PushFont(font ? font : ImGui::GetIO().Fonts->Fonts[0]);
}

/* ---- Controls --------------------------------------------------------------- */

const float kHeight = 56.0f; /* touch-sized */

bool toggle(const char *id, bool *on)
{
  const ImVec2 size(96.0f, kHeight);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  const bool pressed = ImGui::InvisibleButton(id, size);
  if (pressed)
    *on = !*on;
  const float radius = size.y * 0.5f;
  draw->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), *on ? kOn : kOff, radius);
  const float knob_x = *on ? at.x + size.x - radius : at.x + radius;
  draw->AddCircleFilled(ImVec2(knob_x, at.y + radius + 1.5f), radius - 5.0f, IM_COL32(0, 0, 0, 70));
  draw->AddCircleFilled(ImVec2(knob_x, at.y + radius), radius - 6.0f, IM_COL32(240, 242, 246, 255));
  return pressed;
}

bool segmented(const char *id, const Choice *choices, int count, int *value, float width)
{
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float each = width / count;
  ImDrawList *draw = ImGui::GetWindowDrawList();
  bool changed = false;
  draw->AddRectFilled(at, ImVec2(at.x + width, at.y + kHeight), kControl, 10.0f);
  ImGui::PushID(id);
  push(f.small);
  for (int i = 0; i < count; ++i) {
    const ImVec2 cell(at.x + each * i, at.y);
    ImGui::SetCursorScreenPos(cell);
    ImGui::PushID(i);
    if (ImGui::InvisibleButton("##segment", ImVec2(each, kHeight)) && *value != choices[i].value) {
      *value = choices[i].value;
      changed = true;
    }
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();
    const bool selected = *value == choices[i].value;
    if (selected || hovered)
      draw->AddRectFilled(ImVec2(cell.x + 3, cell.y + 3),
                          ImVec2(cell.x + each - 3, cell.y + kHeight - 3),
                          selected ? kGold : kControlHover, 8.0f);
    const ImVec2 text = ImGui::CalcTextSize(choices[i].label);
    draw->AddText(ImVec2(cell.x + (each - text.x) * 0.5f, cell.y + (kHeight - text.y) * 0.5f),
                  selected ? IM_COL32(28, 24, 14, 255) : kText, choices[i].label);
  }
  ImGui::PopFont();
  ImGui::PopID();
  ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + kHeight));
  ImGui::Dummy(ImVec2(width, 0));
  return changed;
}

bool round_button(const char *label, ImVec2 size, ImU32 fill, ImU32 text_color)
{
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const bool pressed = ImGui::InvisibleButton(label, size);
  const bool held = ImGui::IsItemActive();
  const bool hovered = ImGui::IsItemHovered();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  draw->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y),
                      hovered && fill == kControl ? kControlHover : fill, 10.0f);
  if (held)
    draw->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), IM_COL32(0, 0, 0, 60), 10.0f);
  const char *hidden = SDL_strstr(label, "##");
  const char *end = hidden ? hidden : label + SDL_strlen(label);
  const ImVec2 text = ImGui::CalcTextSize(label, end);
  draw->AddText(ImVec2(at.x + (size.x - text.x) * 0.5f, at.y + (size.y - text.y) * 0.5f),
                text_color, label, end);
  return pressed;
}

bool number(const Item &item, int *value, float width)
{
  bool changed = false;
  const float button = kHeight;
  const float slider = width - button * 2 - 20.0f - 90.0f;
  ImGui::PushID(item.key);
  push(f.label);
  if (round_button("-##less", ImVec2(button, kHeight), kControl, kText)) {
    *value = SDL_max(item.minimum, *value - item.step);
    changed = true;
  }
  ImGui::SameLine(0, 10.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, (kHeight - ImGui::GetFontSize()) * 0.5f));
  ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 36.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 8.0f);
  ImGui::PushStyleColor(ImGuiCol_FrameBg, kControl);
  ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, kControlHover);
  ImGui::PushStyleColor(ImGuiCol_FrameBgActive, kControlHover);
  ImGui::PushStyleColor(ImGuiCol_SliderGrab, kGold);
  ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, IM_COL32(240, 206, 120, 255));
  ImGui::SetNextItemWidth(slider);
  int dragged = *value;
  if (ImGui::SliderInt("##slider", &dragged, item.minimum, item.maximum, "",
                       ImGuiSliderFlags_AlwaysClamp)) {
    dragged = (dragged + item.step / 2) / item.step * item.step;
    dragged = SDL_clamp(dragged, item.minimum, item.maximum);
    if (dragged != *value) {
      *value = dragged;
      changed = true;
    }
  }
  ImGui::PopStyleColor(5);
  ImGui::PopStyleVar(4);
  ImGui::SameLine(0, 10.0f);
  if (round_button("+##more", ImVec2(button, kHeight), kControl, kText)) {
    *value = SDL_min(item.maximum, *value + item.step);
    changed = true;
  }
  ImGui::SameLine(0, 14.0f);
  const std::string text = std::to_string(*value);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImGui::GetWindowDrawList()->AddText(
      ImVec2(at.x, at.y + (kHeight - ImGui::GetFontSize()) * 0.5f), kGold, text.c_str());
  ImGui::Dummy(ImVec2(76.0f, kHeight));
  ImGui::PopFont();
  ImGui::PopID();
  return changed;
}

/* A small board: how big cards in hand and play are at this size. */
void card_size_preview(int divisor, float width)
{
  const int wide = shandalar_host_wide_duel_width();
  RECT desktop = {};
  GetClientRect(GetDesktopWindow(), &desktop);
  float screen_w = (float)(wide && int_of("WideDuel") ? wide : desktop.right);
  if (in_duel() && !wide)
    screen_w = (float)desktop.right;
  const float screen_h = (float)desktop.bottom;
  const float height = width * screen_h / screen_w;
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  const float scale = width / screen_w;
  const float card = screen_w / (float)(divisor < 0 ? -divisor : 8) * scale;
  const ImVec2 end(at.x + width, at.y + height);
  draw->AddRectFilled(at, end, IM_COL32(70, 78, 72, 255), 6.0f);
  draw->AddRectFilled(at, ImVec2(at.x + width * 0.25f + 26 * scale, end.y), IM_COL32(40, 52, 70, 255), 6.0f);
  draw->AddRectFilled(ImVec2(at.x + width * 0.04f, at.y + height * 0.27f),
                      ImVec2(at.x + width * 0.04f + height * 0.36f, at.y + height * 0.73f),
                      IM_COL32(150, 118, 76, 255), 3.0f);
  draw->AddLine(ImVec2(at.x + width * 0.25f + 26 * scale, at.y + height * 0.5f),
                ImVec2(end.x, at.y + height * 0.5f), IM_COL32(30, 36, 34, 255), 1.5f);
  const ImU32 face = IM_COL32(224, 208, 170, 255);
  const ImU32 edge = IM_COL32(60, 46, 30, 255);
  /* Your lands, down the right edge. */
  const float land_x = end.x - 10 * scale - card;
  for (int i = 0; i < 3; ++i) {
    const ImVec2 top(land_x, at.y + height * 0.5f + card * 0.5f * scale + i * card * 0.45f);
    if (top.y + card > end.y)
      break;
    draw->AddRectFilled(top, ImVec2(top.x + card * 0.72f, top.y + card), face, 2.0f);
    draw->AddRect(top, ImVec2(top.x + card * 0.72f, top.y + card), edge, 2.0f);
  }
  /* The hand beside them: names on top, the last card whole. */
  const float hand_w = card + 12 * scale;
  const float hand_x = land_x - 6 * scale - hand_w;
  const float step = card * 0.24f;
  const float hand_h = SDL_min(height * 0.62f, step * 5 + card + 30 * scale);
  const ImVec2 hand_top(hand_x, end.y - hand_h);
  draw->AddRectFilled(hand_top, ImVec2(hand_x + hand_w, end.y), IM_COL32(34, 34, 40, 255), 3.0f);
  for (int i = 0; i < 6; ++i) {
    const float y = hand_top.y + 22 * scale + i * step;
    const float bottom = i == 5 ? y + card : y + step;
    if (bottom > end.y)
      break;
    draw->AddRectFilled(ImVec2(hand_x + 6 * scale, y), ImVec2(hand_x + hand_w - 6 * scale, bottom),
                        face, 2.0f);
    draw->AddRect(ImVec2(hand_x + 6 * scale, y), ImVec2(hand_x + hand_w - 6 * scale, bottom), edge,
                  2.0f);
    draw->AddRectFilled(ImVec2(hand_x + 10 * scale, y + step * 0.25f),
                        ImVec2(hand_x + hand_w * 0.7f, y + step * 0.45f),
                        IM_COL32(60, 52, 40, 255));
  }
  draw->AddRect(at, end, kPanelEdge, 6.0f);
  ImGui::Dummy(ImVec2(width, height));
}

/* ---- Rows ------------------------------------------------------------------- */

const float kControlWidth = 470.0f;

/* Label and help on the left; returns where the control goes. */
void row_text(const char *label, const char *help, bool changed, float text_width)
{
  ImDrawList *draw = ImGui::GetWindowDrawList();
  const ImVec2 at = ImGui::GetCursorScreenPos();
  push(f.label);
  if (changed)
    draw->AddCircleFilled(ImVec2(at.x - 14.0f, at.y + ImGui::GetFontSize() * 0.55f), 5.0f, kGold);
  ImGui::PushTextWrapPos(at.x - ImGui::GetWindowPos().x + text_width); /* window-relative */
  ImGui::PushStyleColor(ImGuiCol_Text, kText);
  ImGui::TextUnformatted(label);
  ImGui::PopStyleColor();
  ImGui::PopFont();
  if (help && help[0]) {
    push(f.help);
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::TextWrapped("%s", help);
    ImGui::PopStyleColor();
    ImGui::PopFont();
  }
  ImGui::PopTextWrapPos();
}

void divider(void)
{
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImGui::GetWindowDrawList()->AddLine(ImVec2(at.x, at.y + 12.0f),
                                      ImVec2(at.x + ImGui::GetContentRegionAvail().x, at.y + 12.0f),
                                      kDivider, 1.0f);
  ImGui::Dummy(ImVec2(0, 24.0f));
}

/* A "Reset" under the control, when the player chose something. */
void reset_link(const char *key, float x)
{
  if (!shandalar_user_setting(key))
    return;
  ImGui::SetCursorScreenPos(ImVec2(x, ImGui::GetCursorScreenPos().y + 6.0f));
  push(f.small);
  ImGui::PushID(key);
  const ImVec2 size = ImGui::CalcTextSize("Reset to config.txt");
  const ImVec2 at = ImGui::GetCursorScreenPos();
  if (ImGui::InvisibleButton("##reset", ImVec2(size.x + 16, size.y + 16)))
    shandalar_user_setting_set(key, nullptr);
  ImGui::GetWindowDrawList()->AddText(ImVec2(at.x + 8, at.y + 8),
                                      ImGui::IsItemHovered() ? kText : kGold,
                                      "Reset to config.txt");
  ImGui::PopID();
  ImGui::PopFont();
}

void item_row(const Item &item, float width)
{
  const float text_width = width - kControlWidth - 40.0f;
  const ImVec2 start = ImGui::GetCursorScreenPos();
  const float control_x = start.x + width - kControlWidth;
  const bool changed = shandalar_user_setting(item.key) != nullptr;
  int value = int_of(item.key);

  ImGui::PushID(item.key);
  ImGui::BeginGroup();
  row_text(item.label, item.help, changed, text_width);
  if (!item.live && in_duel()) {
    push(f.small);
    ImGui::PushStyleColor(ImGuiCol_Text, kGold);
    ImGui::TextUnformatted("From the next duel");
    ImGui::PopStyleColor();
    ImGui::PopFont();
  }
  ImGui::EndGroup();
  const float text_bottom = ImGui::GetItemRectMax().y;

  ImGui::SetCursorScreenPos(ImVec2(control_x, start.y));
  ImGui::BeginGroup();
  switch (item.kind) {
  case kToggle: {
    bool on = value != 0;
    ImGui::SetCursorScreenPos(ImVec2(control_x + kControlWidth - 96.0f, start.y));
    if (toggle("##toggle", &on))
      choose(item.key, on ? "1" : "0");
    break;
  }
  case kChoice:
  case kCardSize: {
    bool known = false;
    for (int i = 0; i < item.choice_count; ++i)
      known = known || item.choices[i].value == value;
    if (!known && item.kind == kCardSize) {
      push(f.small);
      ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
      ImGui::Text("Now: %d (from config.txt)", value);
      ImGui::PopStyleColor();
      ImGui::PopFont();
    }
    if (segmented("##choice", item.choices, item.choice_count, &value, kControlWidth))
      choose(item.key, std::to_string(value));
    if (item.kind == kCardSize) {
      ImGui::Dummy(ImVec2(0, 12.0f));
      ImGui::SetCursorScreenPos(ImVec2(control_x + 60.0f, ImGui::GetCursorScreenPos().y));
      card_size_preview(value, kControlWidth - 60.0f);
    }
    break;
  }
  case kNumber:
    if (number(item, &value, kControlWidth))
      choose(item.key, std::to_string(value));
    break;
  }
  reset_link(item.key, control_x);
  ImGui::EndGroup();
  const float bottom = SDL_max(text_bottom, ImGui::GetItemRectMax().y);
  ImGui::SetCursorScreenPos(ImVec2(start.x, bottom));
  ImGui::PopID();
  divider();
}

void all_settings_page(float width)
{
  const float field = 300.0f;
  push(f.help);
  ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
  ImGui::PushTextWrapPos(ImGui::GetCursorScreenPos().x - ImGui::GetWindowPos().x + width);
  ImGui::TextWrapped("Every value, as config.txt has it. What you change here is kept for this "
                     "device and wins over config.txt.");
  ImGui::PopTextWrapPos();
  ImGui::PopStyleColor();
  ImGui::PopFont();
  divider();
  for (const std::string &key : g.all_keys) {
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const FileEntry *entry = file_entry(key.c_str());
    const bool changed = shandalar_user_setting(key.c_str()) != nullptr;
    ImGui::PushID(key.c_str());
    ImGui::BeginGroup();
    row_text(key.c_str(), entry ? entry->comment.c_str() : "", changed, width - field - 40.0f);
    ImGui::EndGroup();
    const float text_bottom = ImGui::GetItemRectMax().y;
    ImGui::SetCursorScreenPos(ImVec2(start.x + width - field, start.y));
    ImGui::BeginGroup();
    push(f.label);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        ImVec2(12.0f, (kHeight - ImGui::GetFontSize()) * 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.0f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, kControl);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, kControlHover);
    ImGui::PushStyleColor(ImGuiCol_Text, kText);
    ImGui::SetNextItemWidth(field);
    if (g.editing != key) {
      SDL_strlcpy(g.edit_buffer, value_of(key.c_str()).c_str(), sizeof(g.edit_buffer));
    }
    ImGui::InputText("##value", g.edit_buffer, sizeof(g.edit_buffer));
    if (ImGui::IsItemActivated())
      g.editing = key;
    if (ImGui::IsItemDeactivatedAfterEdit() || (g.editing == key && ImGui::IsItemDeactivated())) {
      choose(key.c_str(), trim(g.edit_buffer));
      g.editing.clear();
    }
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(2);
    ImGui::PopFont();
    reset_link(key.c_str(), start.x + width - field);
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos(ImVec2(start.x, SDL_max(text_bottom, ImGui::GetItemRectMax().y)));
    ImGui::PopID();
    divider();
  }
  if (shandalar_user_settings_count() > 0) {
    push(f.label);
    if (round_button("Forget all my changes", ImVec2(330.0f, kHeight), kControl, kText)) {
      while (shandalar_user_settings_count() > 0)
        shandalar_user_setting_set(shandalar_user_settings_key(0), nullptr);
    }
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, 20.0f));
  }
  push(f.small);
  ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
  ImGui::TextWrapped("Kept in %s", shandalar_user_settings_path() ? shandalar_user_settings_path() : "?");
  ImGui::PopStyleColor();
  ImGui::PopFont();
}

/* ---- The screen ------------------------------------------------------------- */

/* A finger drags the rows (not from a control: sliders drag themselves), and
 * they glide on when it lets go. */
void finger_scroll(void)
{
  static bool dragging;
  static float velocity;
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
}

void draw_settings(void)
{
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  const float margin = 16.0f;
  const ImVec2 panel_min(margin, margin);
  const ImVec2 panel_max(display.x - margin, display.y - margin);
  const float header = 84.0f;
  const float sidebar = 236.0f;

  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(display);
  if (g.just_opened)
    ImGui::SetNextWindowFocus();
  g.just_opened = false;
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::Begin("##settings", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoScrollWithMouse);
  ImDrawList *draw = ImGui::GetWindowDrawList();
  draw->AddRectFilled(ImVec2(0, 0), display, kBackdrop);
  draw->AddRectFilled(ImVec2(panel_min.x + 2, panel_min.y + 4),
                      ImVec2(panel_max.x + 2, panel_max.y + 4), IM_COL32(0, 0, 0, 120), 14.0f);
  draw->AddRectFilled(panel_min, panel_max, kPanel, 14.0f);
  draw->AddRectFilled(ImVec2(panel_min.x, panel_min.y + header), ImVec2(panel_min.x + sidebar, panel_max.y),
                      kSidebar, 14.0f, ImDrawFlags_RoundCornersBottomLeft);
  draw->AddLine(ImVec2(panel_min.x, panel_min.y + header), ImVec2(panel_max.x, panel_min.y + header),
                kPanelEdge, 1.0f);
  draw->AddRect(panel_min, panel_max, kPanelEdge, 14.0f, 0, 1.5f);

  /* Header: the title, and Done. */
  push(f.title);
  draw->AddText(ImVec2(panel_min.x + 28.0f, panel_min.y + (header - ImGui::GetFontSize()) * 0.5f),
                kGold, "Settings");
  ImGui::PopFont();
  if (!g.note.empty()) {
    push(f.help);
    draw->AddText(ImVec2(panel_min.x + sidebar + 24.0f,
                         panel_min.y + (header - ImGui::GetFontSize()) * 0.5f),
                  kMuted, g.note.c_str());
    ImGui::PopFont();
  }
  push(f.nav);
  ImGui::SetCursorScreenPos(ImVec2(panel_max.x - 20.0f - 160.0f, panel_min.y + (header - kHeight) * 0.5f));
  const bool done = round_button("Done", ImVec2(160.0f, kHeight), kGold, IM_COL32(28, 24, 14, 255));
  ImGui::PopFont();

  /* The pages. */
  push(f.nav);
  for (int i = 0; i < kPageCount; ++i) {
    const ImVec2 at(panel_min.x + 12.0f, panel_min.y + header + 16.0f + i * 80.0f);
    ImGui::SetCursorScreenPos(at);
    ImGui::PushID(i);
    if (ImGui::InvisibleButton("##page", ImVec2(sidebar - 24.0f, 70.0f)) && g.page != i) {
      g.page = i;
      g.editing.clear();
      ImGui::SetNextWindowScroll(ImVec2(0, 0));
    }
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();
    const bool selected = g.page == i;
    if (selected || hovered)
      draw->AddRectFilled(at, ImVec2(at.x + sidebar - 24.0f, at.y + 70.0f),
                          selected ? kSelected : IM_COL32(30, 40, 66, 255), 10.0f);
    if (selected)
      draw->AddRectFilled(ImVec2(at.x, at.y + 14.0f), ImVec2(at.x + 5.0f, at.y + 56.0f), kGold, 2.0f);
    draw->AddText(ImVec2(at.x + 22.0f, at.y + (70.0f - ImGui::GetFontSize()) * 0.5f),
                  selected ? kText : kMuted, kPages[i].name);
  }
  ImGui::PopFont();

  /* The page's rows, scrolled by a finger. */
  const ImVec2 content_min(panel_min.x + sidebar + 8.0f, panel_min.y + header + 4.0f);
  const ImVec2 content_size(panel_max.x - content_min.x - 14.0f, panel_max.y - content_min.y - 4.0f);
  ImGui::SetCursorScreenPos(content_min);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(26.0f, 20.0f)); /* room for the dot */
  ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 10.0f);
  ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, kSelected);
  ImGui::BeginChild("##rows", content_size, ImGuiChildFlags_AlwaysUseWindowPadding);
  finger_scroll();
  const float width = ImGui::GetContentRegionAvail().x - 24.0f;
  const Page &page = kPages[g.page];
  if (page.items) {
    for (int i = 0; i < page.count; ++i)
      if (!page.items[i].wide_only || shandalar_host_wide_duel_width())
        item_row(page.items[i], width);
  } else {
    all_settings_page(width);
  }
  ImGui::Dummy(ImVec2(0, 40.0f));
  ImGui::EndChild();
  ImGui::PopStyleColor(3);
  ImGui::PopStyleVar(2);

  ImGui::End();
  ImGui::PopStyleVar(2);

  if (done || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    apply_and_close();
}

/* A gear by the menus' window buttons (the duel has "Settings..." in its
 * menus instead). */
void draw_gear(void)
{
  RECT rect = {};
  RECT desktop = {};
  if (in_duel() || shandalar_win32_active_dialog() ||
      shandalar_win32_active_popup(nullptr, nullptr, nullptr))
    return;
  /* The menus' window fills the screen: find it where the gear goes. */
  GetClientRect(GetDesktopWindow(), &desktop);
  POINT spot = {(LONG)(desktop.right * 0.8754f), (LONG)(desktop.bottom * 0.0215f)};
  HWND shell = WindowFromPoint(spot);
  while (shell && GetParent(shell) && GetParent(shell) != GetDesktopWindow())
    shell = GetParent(shell);
  if (!shell || shell == GetDesktopWindow() || !IsWindowVisible(shell) ||
      !GetWindowRect(shell, &rect) || rect.right - rect.left < desktop.right * 9 / 10 ||
      rect.bottom - rect.top < desktop.bottom * 9 / 10)
    return;
  const float width = (float)(rect.right - rect.left);
  const float height = (float)(rect.bottom - rect.top);
  /* Left of the shell's minimize button, the same size. */
  const ImVec2 center(rect.left + width * 0.8754f, rect.top + height * 0.0215f);
  const float radius = height * 0.0195f;
  const float reach = SDL_max(radius * 2.0f, 30.0f);

  ImGui::SetNextWindowPos(ImVec2(center.x - reach, center.y - reach));
  ImGui::SetNextWindowSize(ImVec2(reach * 2.0f, reach * 2.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::Begin("##settings-gear", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoFocusOnAppearing);
  const bool pressed = ImGui::InvisibleButton("##gear", ImVec2(reach * 2.0f, reach * 2.0f));
  const bool hovered = ImGui::IsItemHovered();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  const ImU32 ring = hovered ? IM_COL32(240, 226, 170, 255) : IM_COL32(196, 200, 210, 235);
  draw->AddCircleFilled(ImVec2(center.x + 1, center.y + 2), radius, IM_COL32(0, 0, 0, 120));
  draw->AddCircleFilled(center, radius, IM_COL32(28, 34, 48, 225));
  draw->AddCircle(center, radius, ring, 0, 1.6f);
  /* The gear: eight teeth around a wheel with a hole. */
  const float wheel = radius * 0.46f;
  for (int i = 0; i < 8; ++i) {
    const float angle = i * 3.14159265f / 4.0f;
    const ImVec2 direction(SDL_cosf(angle), SDL_sinf(angle));
    const ImVec2 side(-direction.y, direction.x);
    const float inner = wheel * 0.8f;
    const float outer = radius * 0.72f;
    const float half = radius * 0.13f;
    const ImVec2 quad[4] = {
        ImVec2(center.x + direction.x * inner + side.x * half, center.y + direction.y * inner + side.y * half),
        ImVec2(center.x + direction.x * outer + side.x * half, center.y + direction.y * outer + side.y * half),
        ImVec2(center.x + direction.x * outer - side.x * half, center.y + direction.y * outer - side.y * half),
        ImVec2(center.x + direction.x * inner - side.x * half, center.y + direction.y * inner - side.y * half)};
    draw->AddConvexPolyFilled(quad, 4, ring);
  }
  draw->AddCircleFilled(center, wheel, ring);
  draw->AddCircleFilled(center, wheel * 0.42f, IM_COL32(28, 34, 48, 255));
  ImGui::End();
  ImGui::PopStyleVar();
  if (pressed)
    open_settings();
}

void draw_overlay(void)
{
  request_fonts();
  if (g.open)
    draw_settings();
  else
    draw_gear();
}

} // namespace

extern "C" void shandalar_settings_ui_install(void)
{
  shandalar_win32_imgui_set_overlay(draw_overlay);
  shandalar_win32_imgui_set_settings_action(open_settings);
}

/* What a duel could not take while it was on, it takes now. */
extern "C" void shandalar_settings_duel_ended(void)
{
  if (g.reload_after_duel) {
    g.reload_after_duel = false;
    manalinkeh_reload_settings();
  }
}
