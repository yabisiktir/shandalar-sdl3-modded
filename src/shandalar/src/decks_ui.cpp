/* My Decks: the player's decks and the game's, importing deck lists from other
 * programs, and exporting them. It is drawn over the game like the Settings
 * screen, which hosts it. Where decks are kept is platform/deck_folder.h; the
 * list formats are platform/deck_format.h; the look is ui_theme.h. */
#include "decks_ui.h"

#include "deck_cards.h"
#include "decks_share.h"
#include "ui_theme.h"

#include "platform/deck_folder.h"
#include "platform/deck_format.h"
#include "platform/file_io.h"
#include "platform/legacy_io.h"
#include "platform/user_settings.h"
#include "platform/winuser_compat.h"
#include "platform/winuser_sdl_compositor.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <miniz.h>

#include <algorithm>
#include <memory>
#include <set>
#include <string>
#include <vector>

extern "C" {
extern char global_base_directory[];
extern HWND global_main_hwnd;
}

namespace {

using ui::colour;
using ui::font;

const int kMinimumDeck = 40;
const size_t kLargestDeckFile = 1024 * 1024;
const int kMostFiles = 5000;

/* ---- Files ------------------------------------------------------------------ */

using DeckPtr = std::shared_ptr<ShandalarDeck>;

DeckPtr read_deck(const std::string &bytes, const char *file_name)
{
  DeckPtr deck(new ShandalarDeck(), [](ShandalarDeck *old) {
    shandalar_deck_free(old);
    delete old;
  });
  if (!shandalar_deck_read(bytes.data(), bytes.size(), file_name, deck.get()))
    return nullptr;
  if (ShandalarCardIndex *cards = shandalar_deck_cards())
    shandalar_deck_match(deck.get(), cards);
  return deck;
}

std::string lower(std::string text)
{
  for (char &c : text)
    c = (char)SDL_tolower((unsigned char)c);
  return text;
}

/* The game folder's PlayDeck. */
std::string game_folder(void)
{
  std::string path = std::string(global_base_directory) + "/PlayDeck";
  for (char &c : path)
    if (c == '\\')
      c = '/';
#ifndef _WIN32
  char resolved[1024];
  if (shandalar_resolve_existing_path(path.c_str(), resolved, sizeof(resolved)))
    path = resolved;
#endif
  return path;
}

std::string deck_path(const std::string &name)
{
  return game_folder() + "/" + name + ".dck";
}

/* A path SDL opens as it is, past the file layer's redirects. */
std::string raw_path(const std::string &path)
{
#ifndef _WIN32
  char buffer[2048];
  return shandalar_sdl_path(path.c_str(), buffer, sizeof(buffer));
#else
  return path;
#endif
}

bool raw_exists(const std::string &path)
{
  return SDL_GetPathInfo(raw_path(path).c_str(), nullptr);
}

std::string user_folder(void)
{
  const char *folder = shandalar_deck_user_folder();
  return folder ? folder : "";
}

bool load_file(const std::string &path, std::string &bytes)
{
  SDL_IOStream *io = shandalar_open_file_io(path.c_str(), "rb");
  if (!io)
    return false;
  size_t size = 0;
  void *data = SDL_LoadFile_IO(io, &size, true);
  if (!data)
    return false;
  bytes.assign((const char *)data, size);
  SDL_free(data);
  return true;
}

bool save_file(const std::string &path, const void *bytes, size_t size)
{
  SDL_IOStream *io = shandalar_open_file_io(path.c_str(), "wb");
  if (!io)
    return false;
  bool ok = SDL_WriteIO(io, bytes, size) == size;
  ok = SDL_CloseIO(io) && ok;
  shandalar_user_data_sync();
  return ok;
}

/* The deck names (no ".dck") in a folder, merged as the file layer lists it. */
std::vector<std::string> deck_names(const std::string &folder)
{
  std::vector<std::string> names;
  ShandalarFileList list;
  if (folder.empty() || !shandalar_list_files((folder + "/*.dck").c_str(), &list))
    return names;
  for (size_t i = 0; i < list.count; ++i) {
    std::string name = list.names[i];
    const size_t slash = name.find_last_of("/\\");
    if (slash != std::string::npos)
      name.erase(0, slash + 1);
    if (name.size() > 4)
      names.push_back(name.substr(0, name.size() - 4));
  }
  shandalar_free_file_list(&list);
  return names;
}

std::set<std::string> lower_set(const std::vector<std::string> &names)
{
  std::set<std::string> set;
  for (const std::string &name : names)
    set.insert(lower(name));
  return set;
}

std::set<std::string> saved_in_game(void)
{
  std::set<std::string> names;
  shandalar_deck_each_saved_in_game(
      [](const char *name, void *context) {
        ((std::set<std::string> *)context)->insert(lower(name));
      },
      &names);
  return names;
}

/* The list an imported deck came from, kept while it says more than the deck
 * does: cards the game does not have yet, or a sideboard. */
std::string original_path(const std::string &name)
{
  return user_folder() + "/originals/" + name + ".txt";
}

/* ---- State ------------------------------------------------------------------ */

enum class View { Closed, Library, Source, Review, Zip };

struct Row {
  std::string name;
  std::string key; /* lower case, for searching */
  bool yours = false;
  bool edited = false; /* the player's copy of one that came with the game */
  bool described = false;
  int cards = 0;
  int colors = 0;
};

struct Candidate {
  std::string file;
  std::string bytes;
  DeckPtr deck; /* null: not a deck */
  std::string name;
  int found = 0, missing = 0, sideboard = 0, ante = 0;
  bool clash = false; /* another deck already has the name */
  bool same = false;  /* and it is this very deck */
  bool include = true;
};

struct Detail {
  std::string name;
  DeckPtr deck;
  DeckPtr original; /* when some of its cards are not in the deck */
  std::string original_bytes;
};

struct {
  View view = View::Closed;
  bool focus = false;
  std::string note;

  std::vector<Row> rows;
  int yours = 0;
  int filter = 0;
  char search[64] = "";
  std::string selected;
  Detail detail;
  bool confirm_delete = false;

  std::vector<Candidate> candidates;
  std::string batch_title;
  int missing_choice = 0; /* import without them, skip those decks */
  int clash_choice = 0;   /* keep both, replace, skip */
  bool show_ready = false;
  char name[64] = "";

  bool export_open = false;
  bool export_focus = false;
  std::string export_name;
  int export_format = 0;
  std::string export_preview;

  HWND builder = nullptr; /* the deck builder, when it opened the screens */
} g;

void show(View view)
{
  g.view = view;
  g.focus = true;
  g.note.clear();
  g.confirm_delete = false;
}

/* ---- The library ------------------------------------------------------------ */

void load_library(void)
{
  const std::set<std::string> own = lower_set(deck_names(user_folder()));
  const std::set<std::string> saved = saved_in_game();
  const std::string folder = game_folder();
  g.rows.clear();
  g.yours = 0;
  for (const std::string &name : deck_names(folder)) {
    Row row;
    row.name = name;
    row.key = lower(name);
    const bool copy = own.count(row.key) != 0;
    row.yours = copy || saved.count(row.key) != 0;
    row.edited = copy && raw_exists(folder + "/" + name + ".dck");
    g.yours += row.yours;
    g.rows.push_back(row);
  }
  std::sort(g.rows.begin(), g.rows.end(), [](const Row &a, const Row &b) {
    return a.yours != b.yours ? a.yours : a.key < b.key;
  });
  g.detail = Detail();
}

/* Card count and colors, read when the row is first on screen. */
void describe(Row &row)
{
  std::string bytes;
  row.described = true;
  if (!load_file(deck_path(row.name), bytes))
    return;
  if (DeckPtr deck = read_deck(bytes, "deck.dck")) {
    for (int i = 0; i < deck->entry_count; ++i) {
      const ShandalarDeckEntry &entry = deck->entries[i];
      if (entry.sideboard)
        continue;
      row.cards += entry.count;
      if (shandalar_deck_card_kind(entry.card_id) != SHANDALAR_CARD_LAND)
        row.colors |= shandalar_deck_card_color(entry.card_id);
    }
  }
}

std::string color_words(int colors)
{
  static const char *const kNames[] = {"White", "Blue", "Black", "Red", "Green"};
  std::string words;
  for (int i = 0; i < 5; ++i)
    if (colors & (1 << i))
      words += (words.empty() ? "" : " ") + std::string(kNames[i]);
  return words;
}

void select(const std::string &name)
{
  g.selected = name;
  g.confirm_delete = false;
  g.detail = Detail();
}

void load_detail(void)
{
  std::string bytes;
  if (g.selected.empty() || g.detail.name == g.selected)
    return;
  g.detail = Detail();
  g.detail.name = g.selected;
  if (load_file(deck_path(g.selected), bytes))
    g.detail.deck = read_deck(bytes, "deck.dck");
  if (load_file(original_path(g.selected), g.detail.original_bytes))
    g.detail.original = read_deck(g.detail.original_bytes, "original.txt");
}

/* Delete the player's deck; for one that came with the game, their copy. */
void remove_deck(const std::string &name)
{
  char copy[1100];
  const std::string path = deck_path(name);
  if (shandalar_deck_redirect(path.c_str(), 0, copy, sizeof(copy)))
    SDL_RemovePath(copy);
  else
    SDL_RemovePath(raw_path(path).c_str());
  shandalar_deck_note_saved_in_game(name.c_str(), 0);
  SDL_RemovePath(original_path(name).c_str());
  shandalar_user_data_sync();
}

/* ---- Exporting -------------------------------------------------------------- */

bool export_bytes(const std::string &name, int format, std::string &out)
{
  std::string bytes;
  if (!load_file(deck_path(name), bytes))
    return false;
  if (format == 0) {
    out = bytes;
    return true;
  }
  DeckPtr deck = read_deck(bytes, "deck.dck");
  if (!deck)
    return false;
  char *text = shandalar_deck_write_text(deck.get(), shandalar_deck_cards());
  if (!text)
    return false;
  out = text;
  SDL_free(text);
  return true;
}

/* A game file's text as the screen and the clipboard want it. */
std::string as_utf8(const std::string &text)
{
  std::vector<char> out(text.size() * 3 + 1);
  shandalar_deck_to_utf8(text.c_str(), out.data(), out.size());
  return out.data();
}

void update_preview(void)
{
  std::string bytes;
  g.export_preview.clear();
  if (!export_bytes(g.export_name, g.export_format, bytes))
    return;
  const std::string text = as_utf8(bytes);
  size_t end = 0;
  for (int lines = 0; lines < (g.export_format ? 7 : 12) && end != std::string::npos; ++lines)
    end = text.find('\n', end ? end + 1 : 0);
  g.export_preview = text.substr(0, end);
  if (end != std::string::npos && end + 1 < text.size())
    g.export_preview += "\n...";
  g.export_preview.erase(std::remove(g.export_preview.begin(), g.export_preview.end(), '\r'),
                         g.export_preview.end());
}

void open_export(const std::string &name)
{
  g.export_name = name;
  g.export_open = true;
  g.export_focus = true;
  g.note.clear();
  update_preview();
}

/* One zip of every deck of the player's, which Import reads back. */
void export_all(void)
{
  mz_zip_archive zip;
  void *data = nullptr;
  size_t size = 0;
  int added = 0;
  SDL_zero(zip);
  if (!mz_zip_writer_init_heap(&zip, 0, 0)) {
    g.note = "Could not make the zip";
    return;
  }
  const std::set<std::string> own = lower_set(deck_names(user_folder()));
  const std::set<std::string> saved = saved_in_game();
  for (const std::string &name : deck_names(game_folder())) {
    std::string bytes;
    if (!own.count(lower(name)) && !saved.count(lower(name)))
      continue;
    if (load_file(deck_path(name), bytes) &&
        mz_zip_writer_add_mem(&zip, (name + ".dck").c_str(), bytes.data(), bytes.size(),
                              MZ_DEFAULT_COMPRESSION))
      ++added;
  }
  if (!added)
    g.note = "You have no decks of your own yet";
  else if (mz_zip_writer_finalize_heap_archive(&zip, &data, &size))
    shandalar_decks_share("Magic Duel decks.zip", data, size);
  else
    g.note = "Could not make the zip";
  mz_free(data);
  mz_zip_writer_end(&zip);
}

/* ---- Importing -------------------------------------------------------------- */

void add_candidate(const std::string &file, const std::string &bytes)
{
  Candidate candidate;
  candidate.file = file;
  candidate.bytes = bytes;
  candidate.deck = read_deck(bytes, file.c_str());
  g.candidates.push_back(candidate);
}

void add_zip(const std::string &bytes)
{
  mz_zip_archive zip;
  SDL_zero(zip);
  if (!mz_zip_reader_init_mem(&zip, bytes.data(), bytes.size(), 0))
    return;
  const int count = (int)SDL_min((mz_uint)kMostFiles, mz_zip_reader_get_num_files(&zip));
  for (int i = 0; i < count; ++i) {
    mz_zip_archive_file_stat stat;
    if (!mz_zip_reader_file_stat(&zip, i, &stat) || stat.m_is_directory ||
        SDL_strncmp(stat.m_filename, "__MACOSX/", 9) == 0)
      continue;
    const char *name = SDL_strrchr(stat.m_filename, '/');
    name = name ? name + 1 : stat.m_filename;
    if (name[0] == '.')
      continue;
    size_t size = 0;
    void *data = stat.m_uncomp_size <= kLargestDeckFile
                     ? mz_zip_reader_extract_to_heap(&zip, i, &size, 0)
                     : nullptr;
    add_candidate(name, data ? std::string((const char *)data, size) : std::string());
    mz_free(data);
  }
  mz_zip_reader_end(&zip);
}

/* The cards of the main deck, to tell whether two decks are the same. */
std::vector<std::pair<int, int>> main_cards(const ShandalarDeck &deck)
{
  std::vector<std::pair<int, int>> cards;
  for (int i = 0; i < deck.entry_count; ++i)
    if (!deck.entries[i].sideboard && deck.entries[i].card_id >= 0)
      cards.push_back({deck.entries[i].card_id, deck.entries[i].count});
  std::sort(cards.begin(), cards.end());
  return cards;
}

bool same_as_saved(const Candidate &candidate, const std::string &name)
{
  std::string bytes;
  if (!load_file(deck_path(name), bytes))
    return false;
  DeckPtr saved = read_deck(bytes, "deck.dck");
  return saved && main_cards(*saved) == main_cards(*candidate.deck);
}

/* `name`, or with a number after it, whichever no deck has. */
std::string free_name(const std::string &name, const std::set<std::string> &taken)
{
  std::string candidate = name;
  for (int number = 2; taken.count(lower(candidate)); ++number) {
    const std::string suffix = " " + std::to_string(number);
    candidate = name.substr(0, SHANDALAR_DECK_NAME_LIMIT - suffix.size()) + suffix;
  }
  return candidate;
}

void name_candidate(Candidate &candidate)
{
  std::string title = candidate.deck->title;
  if (title.empty()) {
    title = candidate.file;
    const size_t dot = title.rfind('.');
    if (dot != std::string::npos && dot > 0)
      title.erase(dot);
    /* Downloads often come with the name as in the address. */
    for (size_t at; (at = title.find("%20")) != std::string::npos;)
      title.replace(at, 3, " ");
  }
  char name[64];
  shandalar_deck_clean_name(title.c_str(), name, sizeof(name));
  candidate.name = name;
}

void weigh(Candidate &candidate, const std::set<std::string> &existing)
{
  shandalar_deck_totals(candidate.deck.get(), &candidate.found, &candidate.missing);
  for (int i = 0; i < candidate.deck->entry_count; ++i) {
    const ShandalarDeckEntry &entry = candidate.deck->entries[i];
    if (entry.sideboard)
      candidate.sideboard += entry.count;
    else if (entry.card_id >= 0 && shandalar_deck_card_is_ante(entry.card_id))
      candidate.ante += entry.count;
  }
  candidate.clash = existing.count(lower(candidate.name)) != 0;
  candidate.same = candidate.clash && same_as_saved(candidate, candidate.name);
  candidate.include = candidate.found > 0;
}

/* Show what was read: one deck to check, or a report of many. */
void review(const std::string &title, bool single)
{
  const std::set<std::string> existing = lower_set(deck_names(game_folder()));
  int decks = 0;
  for (Candidate &candidate : g.candidates)
    if (candidate.deck) {
      name_candidate(candidate);
      weigh(candidate, existing);
      ++decks;
    }
  g.batch_title = title;
  g.missing_choice = 0;
  g.clash_choice = 0;
  g.show_ready = false;
  if (!decks) {
    g.candidates.clear();
    show(View::Source);
    g.note = "No deck list in " + title;
  } else if (single && g.candidates.size() == 1) {
    SDL_strlcpy(g.name, g.candidates[0].name.c_str(), sizeof(g.name));
    show(View::Review);
  } else {
    show(View::Zip);
  }
}

void take_files(const std::vector<ShandalarPickedFile> &files)
{
  bool zip = false;
  g.candidates.clear();
  for (const ShandalarPickedFile &file : files) {
    if (file.bytes.compare(0, 4, "PK\3\4") == 0) {
      zip = true;
      add_zip(file.bytes);
    } else {
      add_candidate(file.name,
                    file.bytes.size() <= kLargestDeckFile ? file.bytes : std::string());
    }
  }
  if (files.empty())
    return;
  review(files.size() == 1 ? files[0].name
                           : std::to_string(files.size()) + " files",
         !zip && files.size() == 1);
}

void paste(void)
{
  char *text = SDL_GetClipboardText();
  g.candidates.clear();
  if (text && text[0])
    add_candidate("Pasted deck", text);
  SDL_free(text);
  if (g.candidates.empty() || !g.candidates[0].deck) {
    g.candidates.clear();
    g.note = "The clipboard has no deck list";
    return;
  }
  review("the clipboard", true);
}

std::string missing_list(const ShandalarDeck &deck, size_t most)
{
  std::string list;
  size_t listed = 0;
  for (int i = 0; i < deck.entry_count; ++i) {
    const ShandalarDeckEntry &entry = deck.entries[i];
    if (entry.sideboard || entry.card_id >= 0)
      continue;
    if (listed++ == most)
      return list + ", ...";
    list += (list.empty() ? "" : ", ") + std::to_string(entry.count) + " x " + entry.name;
  }
  return list;
}

bool save_candidate(const Candidate &candidate, const std::string &name)
{
  SDL_Time now = 0;
  SDL_DateTime date;
  char day[32] = "";
  if (SDL_GetCurrentTime(&now) && SDL_TimeToDateTime(now, &date, true))
    SDL_snprintf(day, sizeof(day), "%02d/%02d/%04d", date.day, date.month, date.year);
  std::string comments = std::string("Imported from ") + candidate.deck->format + ".";
  if (candidate.missing)
    comments += " Not in the game: " + missing_list(*candidate.deck, 20) + ".";
  size_t size = 0;
  /* A Manalink deck keeps what it says about itself. */
  const bool manalink = SDL_strcmp(candidate.deck->format, "Manalink") == 0;
  char *bytes = shandalar_deck_write_dck(
      candidate.deck.get(), shandalar_deck_cards(), name.c_str(),
      manalink ? candidate.deck->description : "Imported", day,
      manalink && !candidate.missing ? candidate.deck->comments : comments.c_str(), &size);
  if (!bytes)
    return false;
  const bool saved = save_file(deck_path(name), bytes, size);
  SDL_free(bytes);
  if (!saved)
    return false;
  if (candidate.missing || candidate.sideboard) {
    SDL_CreateDirectory((user_folder() + "/originals").c_str());
    save_file(original_path(name), candidate.bytes.data(), candidate.bytes.size());
  } else {
    SDL_RemovePath(original_path(name).c_str());
  }
  return true;
}

/* Whether the batch's choices import this one. */
bool chosen(const Candidate &candidate)
{
  if (!candidate.deck || !candidate.include || !candidate.found || candidate.same)
    return false;
  if (candidate.missing && g.missing_choice == 1)
    return false;
  return !candidate.clash || g.clash_choice != 2;
}

void finish_import(const std::string &last, int count, int failed)
{
  g.candidates.clear();
  load_library();
  if (!last.empty())
    select(last);
  if (g.builder && count == 1 && !failed) {
    /* Show it in the deck builder that asked. */
    shandalar_deck_edit_next(last.c_str());
    PostMessageA(g.builder, WM_COMMAND, SHANDALAR_DECKS_OPEN_COMMAND, 0);
    g.view = View::Closed;
    return;
  }
  show(View::Library);
  if (failed)
    g.note = "Could not write " + std::to_string(failed) + " of the decks";
  else
    g.note = count == 1 ? "Imported " + last : "Imported " + std::to_string(count) + " decks";
}

void import_batch(void)
{
  std::set<std::string> taken = lower_set(deck_names(game_folder()));
  std::string last;
  int count = 0, failed = 0;
  for (const Candidate &candidate : g.candidates) {
    if (!chosen(candidate))
      continue;
    const std::string name = candidate.clash && g.clash_choice == 1
                                 ? candidate.name
                                 : free_name(candidate.name, taken);
    if (save_candidate(candidate, name)) {
      taken.insert(lower(name));
      last = name;
      ++count;
    } else {
      ++failed;
    }
  }
  finish_import(last, count, failed);
}

std::string report(void)
{
  std::string text = g.batch_title + "\n";
  for (const Candidate &candidate : g.candidates) {
    text += "\n" + candidate.file + ": ";
    if (!candidate.deck) {
      text += "not a deck";
      continue;
    }
    text += candidate.name + ", " + std::to_string(candidate.found) + " cards";
    if (candidate.missing)
      text += ", not in the game: " + missing_list(*candidate.deck, 100);
    if (candidate.same)
      text += " (you already have it)";
  }
  return text + "\n";
}

/* ---- Drawing: parts --------------------------------------------------------- */

/* A button in the screen's header, laid out from the right. */
bool header_button(const ui::Screen &screen, float *right, const char *label,
                   ui::ButtonKind kind)
{
  ui::push(font.label);
  const float width = ImGui::CalcTextSize(label, SDL_strstr(label, "##")).x + 48.0f;
  ImGui::PopFont();
  *right -= width;
  ImGui::SetCursorScreenPos(ImVec2(*right, screen.min.y + (ui::kHeader - ui::kHeight) * 0.5f));
  *right -= 12.0f;
  return ui::button(label, width, kind);
}

void header_note(const ui::Screen &screen, float right)
{
  if (g.note.empty())
    return;
  ui::push(font.help);
  const ImVec2 at(screen.min.x + 280.0f,
                  screen.min.y + (ui::kHeader - ImGui::GetFontSize()) * 0.5f);
  screen.draw->PushClipRect(at, ImVec2(right, screen.min.y + ui::kHeader), true);
  screen.draw->AddText(at, colour.muted, g.note.c_str());
  screen.draw->PopClipRect();
  ImGui::PopFont();
}

void dot(ImDrawList *draw, ImVec2 center)
{
  draw->AddCircleFilled(center, 5.0f, colour.accent);
}

/* Text on one line, cut off at `right`. */
void clipped(ImDrawList *draw, ImFont *chosen_font, ImU32 color, ImVec2 at, float right,
             const char *text)
{
  ui::push(chosen_font);
  draw->PushClipRect(at, ImVec2(right, at.y + ImGui::GetFontSize() + 4.0f), true);
  draw->AddText(at, color, text);
  draw->PopClipRect();
  ImGui::PopFont();
}

bool escape(void)
{
  return !g.export_open && !ImGui::GetIO().WantTextInput &&
         ImGui::IsKeyPressed(ImGuiKey_Escape, false);
}

void text_field(const char *id, char *buffer, size_t size, const char *hint, float width)
{
  ui::push(font.label);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                      ImVec2(14.0f, (ui::kHeight - ImGui::GetFontSize()) * 0.5f));
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.0f);
  ImGui::PushStyleColor(ImGuiCol_FrameBg, colour.control);
  ImGui::PushStyleColor(ImGuiCol_Text, colour.text);
  ImGui::SetNextItemWidth(width);
  ImGui::InputTextWithHint(id, hint, buffer, size);
  ImGui::PopStyleColor(2);
  ImGui::PopStyleVar(2);
  ImGui::PopFont();
}

/* ---- Drawing: My Decks ------------------------------------------------------ */

void deck_row(Row &row, float width)
{
  const float height = 58.0f;
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  ImGui::PushID(row.name.c_str());
  if (ImGui::InvisibleButton("##deck", ImVec2(width, height)))
    select(row.name);
  const bool hovered = ImGui::IsItemHovered();
  ImGui::PopID();
  if (!row.described)
    describe(row);
  if (g.selected == row.name)
    ui::surface(draw, at, ImVec2(at.x + width, at.y + height), colour.selected);
  else if (hovered)
    ui::surface(draw, at, ImVec2(at.x + width, at.y + height), colour.hovered);
  draw->AddLine(ImVec2(at.x, at.y + height), ImVec2(at.x + width, at.y + height), colour.divider);
  if (row.yours)
    dot(draw, ImVec2(at.x + 20.0f, at.y + height * 0.5f));

  std::string meta = row.cards ? std::to_string(row.cards) + " cards" : "";
  const std::string colors = color_words(row.colors);
  if (!colors.empty())
    meta += " - " + colors;
  ui::push(font.small);
  const ImVec2 meta_size = ImGui::CalcTextSize(meta.c_str());
  const float meta_x = at.x + width - 16.0f - meta_size.x;
  draw->AddText(ImVec2(meta_x, at.y + (height - meta_size.y) * 0.5f), colour.muted, meta.c_str());
  ImGui::PopFont();

  float name_right = meta_x - 16.0f;
  if (row.edited) {
    ui::push(font.small);
    const ImVec2 size = ImGui::CalcTextSize("edited");
    name_right -= size.x + 20.0f;
    draw->AddRect(ImVec2(name_right + 8.0f, at.y + (height - size.y) * 0.5f - 3.0f),
                  ImVec2(name_right + size.x + 20.0f, at.y + (height + size.y) * 0.5f + 3.0f),
                  colour.divider, 6.0f);
    draw->AddText(ImVec2(name_right + 14.0f, at.y + (height - size.y) * 0.5f), colour.muted,
                  "edited");
    ImGui::PopFont();
  }
  ui::push(font.label);
  const float name_y = at.y + (height - ImGui::GetFontSize()) * 0.5f;
  ImGui::PopFont();
  clipped(draw, font.label, colour.text, ImVec2(at.x + 38.0f, name_y), name_right,
          row.name.c_str());
}

void deck_list(ImVec2 size)
{
  std::vector<Row *> shown;
  const std::string search = lower(g.search);
  for (Row &row : g.rows)
    if ((g.filter == 0 || (g.filter == 1) == row.yours) &&
        (search.empty() || row.key.find(search) != std::string::npos))
      shown.push_back(&row);
  ui::begin_scroll("##decks", size, ImVec2(0, 0));
  const float width = ImGui::GetContentRegionAvail().x - 14.0f;
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
  ImGuiListClipper clipper;
  clipper.Begin((int)shown.size(), 58.0f);
  while (clipper.Step())
    for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
      deck_row(*shown[i], width);
  ImGui::PopStyleVar();
  if (shown.empty())
    ui::text(font.help, colour.muted,
             g.filter == 1 && search.empty() ? "You have no decks of your own yet."
                                             : "No deck has that in its name.");
  ui::end_scroll();
}

void deck_detail(ImVec2 size)
{
  load_detail();
  const Row *row = nullptr;
  for (const Row &candidate : g.rows)
    if (candidate.name == g.selected)
      row = &candidate;
  ui::begin_scroll("##detail", size, ImVec2(20, 18));
  if (!row) {
    ui::text(font.help, colour.muted, "Choose a deck to see it.");
    ui::end_scroll();
    return;
  }
  const float width = ImGui::GetContentRegionAvail().x - 4.0f;
  ui::text(font.title, colour.text, "%s", row->name.c_str());
  ui::text(font.help, row->yours ? colour.accent : colour.muted, "%s",
           row->edited ? "Yours: an edited copy" : row->yours ? "Yours" : "Came with the game");
  if (const DeckPtr &deck = g.detail.deck) {
    int count[3] = {0, 0, 0}, unknown = 0;
    for (int i = 0; i < deck->entry_count; ++i) {
      const ShandalarDeckEntry &entry = deck->entries[i];
      if (entry.sideboard)
        continue;
      if (entry.card_id < 0)
        unknown += entry.count;
      else
        count[shandalar_deck_card_kind(entry.card_id)] += entry.count;
    }
    const int total = count[0] + count[1] + count[2];
    ui::text(font.help, colour.text, "%d cards: %d creatures, %d spells, %d lands", total,
             count[SHANDALAR_CARD_CREATURE], count[SHANDALAR_CARD_SPELL],
             count[SHANDALAR_CARD_LAND]);
    if (total < kMinimumDeck)
      ui::text(font.help, colour.warning, "Duels list decks of %d cards or more.", kMinimumDeck);
    if (unknown)
      ui::text(font.help, colour.warning, "%d cards the game cannot play, so duels hide it.",
               unknown);
  }
  int found = 0, missing = 0;
  if (g.detail.original)
    shandalar_deck_totals(g.detail.original.get(), &found, &missing);
  if (missing) {
    ui::text(font.help, colour.warning, "Imported without %d cards", missing);
    ui::text(font.small, colour.muted, "%s", missing_list(*g.detail.original, 8).c_str());
  }
  ImGui::Dummy(ImVec2(0, 16.0f));
  if (g.detail.original && ui::button("Check the original list", width)) {
    g.candidates.clear();
    add_candidate(row->name + ".txt", g.detail.original_bytes);
    if (g.candidates[0].deck) {
      SDL_strlcpy(g.candidates[0].deck->title, row->name.c_str(),
                  sizeof(g.candidates[0].deck->title));
      review(row->name, true);
      g.clash_choice = 1; /* it is this deck */
    }
  }
  if (ui::button("Edit in Deck Builder", width)) {
    shandalar_deck_edit_next(row->name.c_str());
    if (g.builder)
      PostMessageA(g.builder, WM_COMMAND, SHANDALAR_DECKS_OPEN_COMMAND, 0);
    else
      PostMessageA(global_main_hwnd, SHANDALAR_DECKS_BUILDER_MESSAGE, 0, 0);
    g.view = View::Closed;
  }
  if (ui::button("Export...", width))
    open_export(row->name);
  if (row->yours) {
    const char *label = g.confirm_delete ? "Tap again to do it##delete"
                        : row->edited    ? "Restore the original##delete"
                                         : "Delete##delete";
    if (ui::button(label, width, ui::kQuiet)) {
      if (g.confirm_delete) {
        const std::string name = row->name;
        const bool edited = row->edited;
        remove_deck(name);
        load_library();
        if (edited)
          select(name);
        else
          select("");
        g.confirm_delete = false;
        g.note = (edited ? "Restored " : "Deleted ") + name;
      } else {
        g.confirm_delete = true;
      }
    }
  }
  ui::end_scroll();
}

void draw_library(void)
{
  const ui::Screen screen = ui::begin_screen("##decks-screen", "My Decks", g.focus);
  g.focus = false;
  float right = screen.max.x - 20.0f;
  const bool done = header_button(screen, &right, "Done", ui::kQuiet);
  const bool all = header_button(screen, &right, "Export all mine", ui::kPlain);
  const bool import = header_button(screen, &right, "Import...", ui::kMain);
  header_note(screen, right);

  const float side = SDL_min(380.0f, (screen.max.x - screen.min.x) * 0.36f);
  const float left = screen.max.x - screen.min.x - side;
  const float top = screen.min.y + ui::kHeader + 1.0f;
  ui::side_column(screen.draw, ImVec2(screen.max.x - side, top), ImVec2(screen.max.x, screen.max.y),
                  ImDrawFlags_RoundCornersBottomRight);

  const std::string labels[3] = {"All " + std::to_string(g.rows.size()),
                                 "Yours " + std::to_string(g.yours),
                                 "Came with it " + std::to_string((int)g.rows.size() - g.yours)};
  const char *const names[3] = {labels[0].c_str(), labels[1].c_str(), labels[2].c_str()};
  ImGui::SetCursorScreenPos(ImVec2(screen.min.x + 18.0f, top + 14.0f));
  ui::segmented("##filter", names, 3, &g.filter);
  ImVec2 next(ImGui::GetItemRectMax().x + 14.0f, top + 14.0f);
  float search_width = screen.min.x + left - 18.0f - next.x;
  if (search_width < 160.0f) { /* a narrow screen: search goes below */
    next = ImVec2(screen.min.x + 18.0f, top + 14.0f + ui::kHeight + 10.0f);
    search_width = left - 36.0f;
  }
  ImGui::SetCursorScreenPos(next);
  text_field("##search", g.search, sizeof(g.search), "Search", search_width);
  const float list_top = next.y + ui::kHeight + 10.0f;
  ImGui::SetCursorScreenPos(ImVec2(screen.min.x + 18.0f, list_top));
  deck_list(ImVec2(left - 24.0f, screen.max.y - list_top - 8.0f));

  ImGui::SetCursorScreenPos(ImVec2(screen.max.x - side, top));
  deck_detail(ImVec2(side - 4.0f, screen.max.y - top - 6.0f));
  const bool back = escape();
  ui::end_screen();

  if (import)
    show(View::Source);
  else if (all)
    export_all();
  else if (done || back)
    g.view = View::Closed;
}

/* ---- Drawing: Import -------------------------------------------------------- */

bool choice_card(ImVec2 at, ImVec2 size, const char *title, const char *explanation,
                 const char *label)
{
  ImDrawList *draw = ImGui::GetWindowDrawList();
  draw->AddRect(at, ImVec2(at.x + size.x, at.y + size.y), colour.divider, 14.0f, 0, 1.5f);
  ImGui::SetCursorScreenPos(ImVec2(at.x + 28.0f, at.y + 24.0f));
  ui::push(font.title);
  draw->AddText(ImGui::GetCursorScreenPos(), colour.text, title);
  const float title_height = ImGui::GetFontSize();
  ImGui::PopFont();
  ui::push(font.help);
  draw->AddText(nullptr, 0.0f, ImVec2(at.x + 28.0f, at.y + 40.0f + title_height), colour.muted,
                explanation, nullptr, size.x - 56.0f);
  ImGui::PopFont();
  ImGui::SetCursorScreenPos(ImVec2(at.x + 28.0f, at.y + size.y - 92.0f));
  return ui::button(label, size.x - 56.0f, ui::kMain, 68.0f);
}

void draw_source(void)
{
  const ui::Screen screen = ui::begin_screen("##import-screen", "Import decks", g.focus);
  g.focus = false;
  float right = screen.max.x - 20.0f;
  const bool cancel = header_button(screen, &right, "Cancel", ui::kQuiet);
  header_note(screen, right);

  const float top = screen.min.y + ui::kHeader + 30.0f;
  const float width = screen.max.x - screen.min.x;
  const ImVec2 size((width - 30.0f * 2 - 22.0f) * 0.5f,
                    SDL_min(380.0f, screen.max.y - top - 130.0f));
  const bool from_clipboard =
      choice_card(ImVec2(screen.min.x + 30.0f, top), size, "Paste a list",
                  "Copy a deck list on a website or in a chat, then paste it here. One deck at "
                  "a time.",
                  "Paste from clipboard");
  const bool from_files =
      choice_card(ImVec2(screen.min.x + 52.0f + size.x, top), size, "Choose files",
                  "One deck file, several, or a zip full of them.", "Choose files or zip");
  ImGui::SetCursorScreenPos(ImVec2(screen.min.x + 30.0f, top + size.y + 24.0f));
  ImGui::PushTextWrapPos(screen.max.x - 30.0f);
  ui::push(font.help);
  ImGui::PushStyleColor(ImGuiCol_Text, colour.muted);
  ImGui::TextWrapped("Reads Magic Duel and Manalink .dck, Forge, XMage, Magic Workstation "
                     ".mwDeck, MTG Arena and MTGO text, Cockatrice .cod and MTGO .dek.");
  ImGui::PopStyleColor();
  ImGui::PopFont();
  ImGui::PopTextWrapPos();
  const bool back = escape();
  ui::end_screen();

  if (from_clipboard)
    paste();
  else if (from_files)
    shandalar_decks_pick_files();
  else if (cancel || back)
    show(View::Library);
}

/* ---- Drawing: one deck ------------------------------------------------------ */

void card_line(const ShandalarDeckEntry &entry, float width)
{
  const float height = 46.0f;
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  const bool known = entry.card_id >= 0;
  const char *state = entry.sideboard ? "sideboard" : known ? "found" : "not in the game";
  const std::string count = std::to_string(entry.count);
  ui::push(font.help);
  const float y = at.y + (height - ImGui::GetFontSize()) * 0.5f;
  const ImVec2 count_size = ImGui::CalcTextSize(count.c_str());
  const ImVec2 state_size = ImGui::CalcTextSize(state);
  draw->AddText(ImVec2(at.x + 34.0f - count_size.x, y), colour.muted, count.c_str());
  draw->AddText(ImVec2(at.x + width - state_size.x, y),
                entry.sideboard ? colour.muted : known ? colour.on : colour.warning, state);
  ImGui::PopFont();
  clipped(draw, font.help, entry.sideboard ? colour.muted : colour.text, ImVec2(at.x + 52.0f, y),
          at.x + width - state_size.x - 14.0f, entry.name);
  draw->AddLine(ImVec2(at.x, at.y + height), ImVec2(at.x + width, at.y + height), colour.divider);
  ImGui::Dummy(ImVec2(width, height));
}

void draw_review(void)
{
  Candidate &candidate = g.candidates[0];
  const std::set<std::string> existing = lower_set(deck_names(game_folder()));
  const ui::Screen screen = ui::begin_screen("##review-screen", "Check the deck", g.focus);
  g.focus = false;
  float right = screen.max.x - 20.0f;
  const bool cancel = header_button(screen, &right, "Cancel", ui::kQuiet);
  header_note(screen, right);

  const float side = SDL_min(440.0f, (screen.max.x - screen.min.x) * 0.42f);
  const float left = screen.max.x - screen.min.x - side;
  const float top = screen.min.y + ui::kHeader + 1.0f;
  ui::side_column(screen.draw, ImVec2(screen.max.x - side, top), ImVec2(screen.max.x, screen.max.y),
                  ImDrawFlags_RoundCornersBottomRight);

  ImGui::SetCursorScreenPos(ImVec2(screen.min.x + 10.0f, top + 6.0f));
  ui::begin_scroll("##cards", ImVec2(left - 14.0f, screen.max.y - top - 12.0f), ImVec2(18, 10));
  const float width = ImGui::GetContentRegionAvail().x - 14.0f;
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
  /* Missing cards first, then the deck, then the sideboard. */
  for (int pass = 0; pass < 3; ++pass)
    for (int i = 0; i < candidate.deck->entry_count; ++i) {
      const ShandalarDeckEntry &entry = candidate.deck->entries[i];
      if ((entry.sideboard ? 2 : entry.card_id < 0 ? 0 : 1) == pass)
        card_line(entry, width);
    }
  ImGui::PopStyleVar();
  ui::end_scroll();

  ImGui::SetCursorScreenPos(ImVec2(screen.max.x - side, top));
  ui::begin_scroll("##choices", ImVec2(side - 4.0f, screen.max.y - top - 6.0f), ImVec2(22, 18));
  const float inner = ImGui::GetContentRegionAvail().x - 4.0f;
  ui::text(font.help, colour.muted, "Deck name");
  text_field("##name", g.name, sizeof(g.name), "Deck name", inner);
  char cleaned[64];
  shandalar_deck_clean_name(g.name, cleaned, sizeof(cleaned));
  const bool clash = existing.count(lower(cleaned)) != 0;
  if (clash) {
    static const char *const kChoices[] = {"Keep both", "Replace"};
    int choice = g.clash_choice == 1 ? 1 : 0;
    ui::text(font.help, colour.warning, "You already have \"%s\".", cleaned);
    if (ui::segmented("##clash", kChoices, 2, &choice, inner))
      g.clash_choice = choice;
    if (g.clash_choice != 1)
      ui::text(font.small, colour.muted, "This one will be \"%s\".",
               free_name(cleaned, existing).c_str());
  } else if (SDL_strcmp(cleaned, g.name) != 0) {
    ui::text(font.small, colour.muted, "Saved as \"%s\".", cleaned);
  }
  ui::text(font.help, colour.muted, "Read as: %s", candidate.deck->format);
  ui::text(font.title, colour.text, "%d of %d cards found", candidate.found,
           candidate.found + candidate.missing);
  if (candidate.found >= kMinimumDeck)
    ui::text(font.help, colour.on, "Enough to duel (%d needed).", kMinimumDeck);
  else
    ui::text(font.help, colour.warning,
             "Duels need %d cards: add %d more in the Deck Builder.", kMinimumDeck,
             kMinimumDeck - candidate.found);
  if (candidate.ante)
    ui::text(font.help, colour.muted, "It has ante cards, so duels without ante hide it.");
  if (candidate.sideboard)
    ui::text(font.help, colour.muted, "The sideboard (%d cards) is not imported.",
             candidate.sideboard);
  if (candidate.missing || candidate.sideboard)
    ui::text(font.small, colour.muted,
             "The full list is kept with the deck, so those cards can be added later.");
  ImGui::Dummy(ImVec2(0, 14.0f));
  const std::string label =
      candidate.missing ? "Import without " + std::to_string(candidate.missing) + " cards"
                        : std::string("Import");
  bool import = false;
  if (candidate.found)
    import = ui::button(label.c_str(), inner, ui::kMain, 64.0f);
  else
    ui::text(font.help, colour.warning, "The game has none of these cards.");
  const bool refuse = ui::button("Don't import", inner);
  ui::end_scroll();
  const bool back = escape();
  ui::end_screen();

  if (import) {
    const std::string name = clash && g.clash_choice != 1 ? free_name(cleaned, existing)
                                                          : std::string(cleaned);
    const bool saved = save_candidate(candidate, name);
    finish_import(saved ? name : std::string(), saved, !saved);
  } else if (cancel || refuse || back) {
    g.candidates.clear();
    show(View::Source);
  }
}

/* ---- Drawing: many decks ---------------------------------------------------- */

/* The heading of one group of the report, with its choice on the right. */
void group_heading(const char *title, int count, const char *const *choices, int choice_count,
                   int *choice, float width)
{
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ui::push(font.label);
  const std::string text = std::string(title) + " - " + std::to_string(count);
  ImGui::GetWindowDrawList()->AddText(
      ImVec2(at.x, at.y + (ui::kHeight - ImGui::GetFontSize()) * 0.5f), colour.accent,
      text.c_str());
  const float text_width = ImGui::CalcTextSize(text.c_str()).x;
  ImGui::PopFont();
  if (choice) {
    float needed = 0.0f;
    ui::push(font.small);
    for (int i = 0; i < choice_count; ++i)
      needed += ImGui::CalcTextSize(choices[i]).x + 34.0f;
    ImGui::PopFont();
    const bool beside = text_width + needed + 20.0f < width;
    ImGui::SetCursorScreenPos(beside ? ImVec2(at.x + width - needed, at.y)
                                     : ImVec2(at.x, at.y + ui::kHeight));
    ui::segmented(title, choices, choice_count, choice);
  } else {
    ImGui::Dummy(ImVec2(width, ui::kHeight));
  }
}

void report_line(Candidate *candidate, const std::string &name, const std::string &note,
                 ImU32 note_color, float width)
{
  const float height = 46.0f;
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImDrawList *draw = ImGui::GetWindowDrawList();
  if (candidate) {
    ImGui::PushID(candidate);
    if (ImGui::InvisibleButton("##include", ImVec2(width, height)))
      candidate->include = !candidate->include;
    ImGui::PopID();
    const ImVec2 box(at.x + 2.0f, at.y + 10.0f);
    ui::surface(draw, box, ImVec2(box.x + 26.0f, box.y + 26.0f),
                candidate->include ? colour.accent : colour.control, 6.0f);
    if (candidate->include) {
      const ImVec2 tick[3] = {ImVec2(box.x + 6, box.y + 14), ImVec2(box.x + 11, box.y + 19),
                              ImVec2(box.x + 20, box.y + 8)};
      draw->AddPolyline(tick, 3, colour.on_accent, 0, 3.0f);
    }
  } else {
    ImGui::Dummy(ImVec2(width, height));
  }
  ui::push(font.help);
  const float y = at.y + (height - ImGui::GetFontSize()) * 0.5f;
  ImGui::PopFont();
  const float column = at.x + 44.0f + SDL_min(320.0f, width * 0.36f);
  clipped(draw, font.help, colour.text, ImVec2(at.x + 44.0f, y), column - 14.0f, name.c_str());
  clipped(draw, font.help, note_color, ImVec2(column, y), at.x + width, note.c_str());
  draw->AddLine(ImVec2(at.x, at.y + height), ImVec2(at.x + width, at.y + height), colour.divider);
}

void draw_batch(void)
{
  std::vector<Candidate *> missing, clashes, ready, same, rejected;
  int importing = 0;
  std::set<std::string> taken = lower_set(deck_names(game_folder()));
  for (Candidate &candidate : g.candidates) {
    if (!candidate.deck || !candidate.found)
      rejected.push_back(&candidate);
    else if (candidate.same)
      same.push_back(&candidate);
    else if (candidate.missing)
      missing.push_back(&candidate);
    else if (candidate.clash)
      clashes.push_back(&candidate);
    else
      ready.push_back(&candidate);
    importing += chosen(candidate);
  }

  /* "decks.zip: 18 files", or "3 files" when several were picked. */
  std::string title = std::to_string(g.candidates.size()) + " files";
  if (g.batch_title.size() > 4 && lower(g.batch_title).rfind(".zip") == g.batch_title.size() - 4)
    title = g.batch_title + ": " + title;
  const ui::Screen screen = ui::begin_screen("##batch-screen", title.c_str(), g.focus);
  g.focus = false;
  float right = screen.max.x - 20.0f;
  const std::string label =
      "Import " + std::to_string(importing) + (importing == 1 ? " deck" : " decks") + "##go";
  const bool import = header_button(screen, &right, label.c_str(), ui::kMain);
  const bool cancel = header_button(screen, &right, "Cancel", ui::kQuiet);
  const bool copy = header_button(screen, &right, "Copy report", ui::kPlain);
  header_note(screen, right);

  const float top = screen.min.y + ui::kHeader + 1.0f;
  ImGui::SetCursorScreenPos(ImVec2(screen.min.x + 8.0f, top + 4.0f));
  ui::begin_scroll("##report", ImVec2(screen.max.x - screen.min.x - 14.0f,
                                      screen.max.y - top - 10.0f),
                   ImVec2(20, 8));
  const float width = ImGui::GetContentRegionAvail().x - 14.0f;
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
  if (!missing.empty()) {
    static const char *const kChoices[] = {"Import without them", "Skip these decks"};
    group_heading("Missing cards", (int)missing.size(), kChoices, 2, &g.missing_choice, width);
    for (Candidate *candidate : missing)
      report_line(g.missing_choice ? nullptr : candidate, candidate->name,
                  std::to_string(candidate->missing) +
                      " missing: " + missing_list(*candidate->deck, 4),
                  colour.warning, width);
  }
  int clashing = 0;
  for (const Candidate &candidate : g.candidates)
    clashing += candidate.deck && candidate.found && !candidate.same && candidate.clash;
  if (clashing) {
    static const char *const kChoices[] = {"Keep both", "Replace", "Skip"};
    group_heading("Name already taken", clashing, kChoices, 3, &g.clash_choice, width);
    for (Candidate *candidate : clashes)
      report_line(nullptr, candidate->name,
                  g.clash_choice == 0 ? "Will be saved as \"" +
                                            free_name(candidate->name, taken) + "\""
                  : g.clash_choice == 1 ? "Replaces the one you have"
                                        : "Not imported",
                  colour.muted, width);
  }
  if (!ready.empty()) {
    group_heading("Ready", (int)ready.size(), nullptr, 0, nullptr, width);
    const size_t shown = g.show_ready || ready.size() <= 4 ? ready.size() : 3;
    for (size_t i = 0; i < shown; ++i)
      report_line(ready[i], ready[i]->name, std::to_string(ready[i]->found) + " cards",
                  colour.muted, width);
    if (shown < ready.size()) {
      const std::string all = "Show all " + std::to_string(ready.size());
      if (ui::button(all.c_str(), 0.0f, ui::kQuiet))
        g.show_ready = true;
    }
  }
  if (!same.empty()) {
    group_heading("You already have these", (int)same.size(), nullptr, 0, nullptr, width);
    for (Candidate *candidate : same)
      report_line(nullptr, candidate->name, "Nothing to do", colour.muted, width);
  }
  if (!rejected.empty()) {
    group_heading("Not imported", (int)rejected.size(), nullptr, 0, nullptr, width);
    for (Candidate *candidate : rejected)
      report_line(nullptr, candidate->file,
                  candidate->deck ? "The game has none of its cards" : "No card lines found",
                  colour.muted, width);
  }
  ImGui::Dummy(ImVec2(width, 30.0f));
  ImGui::PopStyleVar();
  ui::end_scroll();
  const bool back = escape();
  ui::end_screen();

  if (import && importing) {
    import_batch();
  } else if (copy) {
    SDL_SetClipboardText(report().c_str());
    g.note = "Report copied";
  } else if (cancel || back) {
    g.candidates.clear();
    show(View::Source);
  }
}

/* ---- Drawing: Export -------------------------------------------------------- */

void draw_export(void)
{
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  const ImVec2 size(SDL_min(760.0f, display.x - 40.0f), SDL_min(600.0f, display.y - 40.0f));
  const ImVec2 corner((display.x - size.x) * 0.5f, (display.y - size.y) * 0.5f);
  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(display);
  if (g.export_focus)
    ImGui::SetNextWindowFocus();
  g.export_focus = false;
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::Begin("##export", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
  ImDrawList *draw = ImGui::GetWindowDrawList();
  draw->AddRectFilled(ImVec2(0, 0), display, colour.backdrop);
  ui::sheet(draw, corner, ImVec2(corner.x + size.x, corner.y + size.y));

  const float inner = size.x - 60.0f;
  ImGui::SetCursorScreenPos(ImVec2(corner.x + size.x - 30.0f - 120.0f, corner.y + 20.0f));
  const bool close = ui::button("Close", 120.0f, ui::kQuiet);
  const std::string title = "Export \"" + g.export_name + "\"";
  clipped(draw, font.title, colour.accent, ImVec2(corner.x + 30.0f, corner.y + 30.0f),
          corner.x + size.x - 170.0f, title.c_str());

  static const char *const kFormats[] = {"Magic Duel (.dck)", "Text list (other programs)"};
  ImGui::SetCursorScreenPos(ImVec2(corner.x + 30.0f, corner.y + 94.0f));
  if (ui::segmented("##format", kFormats, 2, &g.export_format, inner))
    update_preview();

  const ImVec2 box_min(corner.x + 30.0f, corner.y + 164.0f);
  const ImVec2 box_max(corner.x + size.x - 30.0f, corner.y + size.y - 130.0f);
  ui::surface(draw, box_min, box_max, colour.sidebar);
  ui::push(font.small);
  draw->PushClipRect(box_min, box_max, true);
  draw->AddText(ImVec2(box_min.x + 16.0f, box_min.y + 12.0f), colour.muted,
                g.export_preview.c_str());
  draw->PopClipRect();
  ImGui::PopFont();

  const float half = (inner - 14.0f) * 0.5f;
  ImGui::SetCursorScreenPos(ImVec2(corner.x + 30.0f, box_max.y + 16.0f));
  const bool copy = ui::button("Copy to clipboard", half, ui::kMain, 64.0f);
  ImGui::SetCursorScreenPos(ImVec2(corner.x + 44.0f + half, box_max.y + 16.0f));
  const bool share = ui::button("Share or save file...", half, ui::kPlain, 64.0f);
  if (!g.note.empty()) {
    ImGui::SetCursorScreenPos(ImVec2(corner.x + 30.0f, box_max.y + 90.0f));
    ui::text(font.help, colour.muted, "%s", g.note.c_str());
  }
  const bool back = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
  ImGui::End();
  ImGui::PopStyleVar(2);

  std::string bytes;
  if (copy && export_bytes(g.export_name, g.export_format, bytes)) {
    SDL_SetClipboardText(as_utf8(bytes).c_str());
    g.note = "Copied";
  } else if (share && export_bytes(g.export_name, g.export_format, bytes)) {
    shandalar_decks_share((g.export_name + (g.export_format ? ".txt" : ".dck")).c_str(),
                          bytes.data(), bytes.size());
  } else if (close || back) {
    g.export_open = false;
    g.note.clear();
  }
}

/* ---- The screens ------------------------------------------------------------ */

bool screens_open(void)
{
  return g.view != View::Closed || g.export_open;
}

bool draw(void)
{
  if (!screens_open())
    return false;
  std::vector<ShandalarPickedFile> picked;
  if (shandalar_decks_take_picked(picked) &&
      (g.view == View::Source || g.view == View::Library))
    take_files(picked);

  switch (g.view) {
  case View::Library: draw_library(); break;
  case View::Source: draw_source(); break;
  case View::Review: draw_review(); break;
  case View::Zip: draw_batch(); break;
  case View::Closed: break;
  }
  if (g.export_open)
    draw_export();
  if (!screens_open()) {
    g.rows.clear();
    g.detail = Detail();
    shandalar_win32_set_overlay_input(0);
  }
  return true;
}

/* The deck builder and the Tools page ask for the screens. */
void open_screens(int screen, const char *deck_name, void *builder)
{
  if (!shandalar_deck_cards())
    return;
  g.builder = (HWND)builder;
  g.export_open = false;
  g.candidates.clear();
  g.filter = 0;
  g.search[0] = '\0';
  g.selected.clear();
  if (screen == SHANDALAR_DECKS_EXPORT) {
    g.view = View::Closed;
    open_export(deck_name ? deck_name : "");
  } else {
    load_library();
    show(screen == SHANDALAR_DECKS_IMPORT ? View::Source : View::Library);
  }
  shandalar_win32_set_overlay_input(1);
}

/* ---- Settings' "Decks" page ------------------------------------------------- */

/* The decks that are not where new ones go. */
std::vector<std::string> decks_elsewhere(void)
{
  std::vector<std::string> names;
  const std::string folder = game_folder();
  if (shandalar_deck_save_in_game()) {
    for (const std::string &name : deck_names(user_folder()))
      /* An edited copy stays: it would overwrite the game's deck. */
      if (!raw_exists(folder + "/" + name + ".dck"))
        names.push_back(name);
  } else {
    const std::set<std::string> saved = saved_in_game();
    const std::set<std::string> own = lower_set(deck_names(user_folder()));
    for (const std::string &name : deck_names(folder))
      if (saved.count(lower(name)) && !own.count(lower(name)))
        names.push_back(name);
  }
  return names;
}

int move_decks(const std::vector<std::string> &names)
{
  const bool to_game = shandalar_deck_save_in_game();
  const std::string game = game_folder();
  const std::string own = user_folder();
  int moved = 0;
  SDL_CreateDirectory(own.c_str());
  for (const std::string &name : names) {
    const std::string from = to_game ? own + "/" + name + ".dck" : game + "/" + name + ".dck";
    const std::string to = to_game ? game + "/" + name + ".dck" : own + "/" + name + ".dck";
    size_t size = 0;
    void *data = SDL_LoadFile(raw_path(from).c_str(), &size);
    if (data && SDL_SaveFile(raw_path(to).c_str(), data, size) &&
        SDL_RemovePath(raw_path(from).c_str())) {
      shandalar_deck_note_saved_in_game(name.c_str(), to_game);
      ++moved;
    }
    SDL_free(data);
  }
  shandalar_user_data_sync();
  return moved;
}

/* A settings row: what it is on the left, its control on the right. */
struct SettingsRow {
  ImVec2 start, control;
  float bottom; /* of the text, then of whichever is lower */
};

SettingsRow settings_row(const char *title, const char *help, float width, float control)
{
  SettingsRow row;
  row.start = ImGui::GetCursorScreenPos();
  ImGui::BeginGroup();
  ImGui::PushTextWrapPos(row.start.x - ImGui::GetWindowPos().x + width - control - 30.0f);
  ui::push(font.label);
  ImGui::TextUnformatted(title);
  ImGui::PopFont();
  ui::push(font.help);
  ImGui::PushStyleColor(ImGuiCol_Text, colour.muted);
  ImGui::TextWrapped("%s", help);
  ImGui::PopStyleColor();
  ImGui::PopFont();
  ImGui::PopTextWrapPos();
  ImGui::EndGroup();
  row.bottom = ImGui::GetItemRectMax().y;
  row.control = ImVec2(row.start.x + width - control, row.start.y);
  ImGui::SetCursorScreenPos(row.control);
  return row;
}

void settings_row_end(const SettingsRow &row, bool has_control)
{
  const float bottom =
      has_control ? SDL_max(row.bottom, row.start.y + ui::kHeight) : row.bottom;
  ImGui::SetCursorScreenPos(ImVec2(row.start.x, bottom));
  ui::divider();
}

void settings_page(float width)
{
  const float control = SDL_min(360.0f, width * 0.45f);
  static std::string moved_note;

  static const char *const kPlaces[] = {"My folder", "Game folder"};
  int place = shandalar_deck_save_in_game();
  SettingsRow row = settings_row(
      "Save my decks in",
      "Your folder survives game updates. The game folder keeps decks beside the game, for a "
      "copy you carry around.",
      width, control);
  if (ui::segmented("##place", kPlaces, 2, &place, control)) {
    shandalar_user_setting_set("SaveDecksInGameFolder", place ? "1" : "0");
    moved_note.clear();
  }
  settings_row_end(row, true);

#ifndef SHANDALAR_MOBILE
  const std::string where = place ? game_folder() : user_folder();
  row = settings_row("Where that is now", where.c_str(), width, control);
  if (ui::button("Open folder", control)) {
    SDL_CreateDirectory(where.c_str());
    SDL_OpenURL(("file://" + where).c_str());
  }
  settings_row_end(row, true);
#else
  /* A phone's paths cannot be opened; say what the place means instead. */
  row = settings_row("Where that is now",
                     place ? "With the game's data, if it can be written to."
                           : "In the app's own storage, kept when the app is updated.",
                     width, control);
  settings_row_end(row, false);
#endif

  const std::vector<std::string> elsewhere = decks_elsewhere();
  if (!elsewhere.empty() || !moved_note.empty()) {
    row = settings_row("Decks saved elsewhere",
                       !moved_note.empty()
                           ? moved_note.c_str()
                           : "They stay listed. Move them to have them in one place.",
                       width, control);
    if (!elsewhere.empty()) {
      const std::string label = "Move " + std::to_string(elsewhere.size()) +
                                (elsewhere.size() == 1 ? " deck here" : " decks here");
      if (ui::button(label.c_str(), control))
        moved_note = "Moved " + std::to_string(move_decks(elsewhere)) + " of " +
                     std::to_string(elsewhere.size()) + ".";
    }
    settings_row_end(row, !elsewhere.empty());
  }

  row = settings_row("Back up my decks", "One zip with every deck you made or imported.", width,
                     control);
  if (ui::button("Export all mine", control))
    export_all();
  settings_row_end(row, true);
  if (!g.note.empty())
    ui::text(font.help, colour.muted, "%s", g.note.c_str());
}

const ShandalarDecksPanels kPanels = {draw, settings_page};

} // namespace

extern "C" void shandalar_decks_ui_install(void)
{
  shandalar_settings_ui_set_decks(&kPanels);
  shandalar_deck_set_screens(open_screens);
}
