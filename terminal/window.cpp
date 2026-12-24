// What the terminal's windows do in the same way on each system. The rest is in window_windows.cpp and window_linux.cpp.

#include "window.hpp"
#include "keys.hpp"
#include "pane.hpp"
#include "place.hpp"

#include <SDL3/SDL.h>

#include <filesystem>
#include <fstream>

namespace terminal {

namespace {
bool closing_hides = false;
Panel* the_panel = nullptr;
} // namespace

void hear_closing(Panel* panel) { the_panel = panel; }

namespace {
bool SDLCALL change_event(void*, SDL_Event* e) {
  if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) {
    if (e->key.scancode == SDL_SCANCODE_F1) e->key.scancode = SDL_Scancode(f1_as);
    if (e->key.scancode == SDL_SCANCODE_F11) e->key.scancode = SDL_Scancode(f11_as);
    if (e->key.scancode == SDL_SCANCODE_F12) e->key.scancode = SDL_Scancode(f12_as);
  }
  if (closing_hides && (e->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED || (e->type == SDL_EVENT_QUIT && !quit_is_the_systems()))) {
    if (the_panel) the_panel->put_away();
    return false;
  }
  return true;
}
} // namespace

void take_all_keys(bool panel) {
  closing_hides = panel;
  before_windows(panel);
  SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1"); // SDL thinks of games: it would keep the screen on for as long as this is open
  SDL_SetEventFilter(change_event, nullptr);
}

bool write_whole(const std::filesystem::path& file, const std::string& text) {
  std::error_code bad;
  std::filesystem::create_directories(file.parent_path(), bad);
  const std::filesystem::path next = file.wstring() + L".next";
  {
    std::ofstream out(next, std::ios::binary);
    out << text;
    if (!out.flush()) return false;
  }
  std::filesystem::rename(next, file, bad);
  return !bad;
}

void copy_words(const std::string& words) { SDL_SetClipboardText(words.c_str()); }

void caret_is_at(const zen::Rectangle& where) {
  static SDL_Rect was{};
  const SDL_Rect now{int(where.x), int(where.y), int(where.width), int(where.height)};
  SDL_Window* w = SDL_GetKeyboardFocus();
  if (!w || SDL_RectsEqual(&was, &now)) return;
  was = now, SDL_SetTextInputArea(w, &now, 0);
}

void clip(Pane& pane) {
  if (const std::string words = pane.copied(); !words.empty()) copy_words(words);
  if (const std::string words = pane.picked(); !words.empty()) SDL_SetPrimarySelectionText(words.c_str());
  if (!pane.wants_picked()) return;
  if (char* words = SDL_GetPrimarySelectionText()) pane.paste(words), SDL_free(words);
}

} // namespace terminal
