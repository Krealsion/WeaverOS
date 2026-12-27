// What the terminal's windows do in the same way on each system. The rest is in window_windows.cpp and window_linux.cpp.

#include "window.hpp"
#include "beside.hpp"
#include "keys.hpp"
#include "pane.hpp"
#include "place.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <utility>

namespace terminal {

namespace {
bool closing_hides = false;
bool step_by_step = false; ///< the terminal lets go on what waits, at the end of each step; the window of one program has nobody who would
Panel* the_panel = nullptr;
} // namespace

void hear_closing(Panel* panel) { the_panel = panel; }

// A step knows where the mouse is at its end, and not where it was as a button went down. In a slow one, press, way and release would
// come together, and a line that is dragged was never taken hold of. So what the mouse does after a button waits for the next step.
namespace {
std::deque<SDL_Event> mouse_waits;
bool button_went = false;
bool mouse_has_to_wait(const SDL_Event& e) {
  const bool button = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP;
  if (!button && e.type != SDL_EVENT_MOUSE_MOTION && e.type != SDL_EVENT_MOUSE_WHEEL && e.type != SDL_EVENT_WINDOW_MOUSE_ENTER && e.type != SDL_EVENT_WINDOW_MOUSE_LEAVE) return false;
  if (button_went && mouse_waits.size() < 200) return mouse_waits.push_back(e), true;
  return button_went = button_went || button, false;
}
/// What a key writes waits in the same row as the keys: before a Backspace that it stood behind it would be gone, and that would take a
/// letter of what was there already. SDL has its words for a moment only, so they are kept here: the last thousand, as after a slow
/// picture several steps are taken before anybody looks at the events again.
struct Waiting {
  SDL_Event e;
  std::string words;
};
std::deque<Waiting> keys_wait;
std::deque<std::string> words_given;
KeysAre keys_are = KeysAre::Written;
bool key_went = false;
bool may_write = false; ///< the key that went last did not write yet
bool let_go = false;    ///< and the one before the next words was a repeat that is not kept: so are they
bool of_menu = false;   ///< it was the menu's, and is still down
/// It is for the window and writes nothing. Ctrl and Alt together write on some keyboards.
bool is_a_chord(const SDL_KeyboardEvent& k) {
  if (k.scancode >= SDL_SCANCODE_LCTRL && k.scancode <= SDL_SCANCODE_RGUI) return false;
  return bool(k.mod & SDL_KMOD_CTRL) != bool(k.mod & SDL_KMOD_ALT) || (k.scancode >= SDL_SCANCODE_F1 && k.scancode <= SDL_SCANCODE_F12) || k.scancode == f1_as || k.scancode == f11_as || k.scancode == f12_as;
}
bool key_has_to_wait(const SDL_Event& e) {
  const bool words = e.type == SDL_EVENT_TEXT_INPUT;
  if (!words && e.type != SDL_EVENT_KEY_DOWN && e.type != SDL_EVENT_KEY_UP) return false;
  if (const bool its = std::exchange(let_go, false); words && its) return true;
  if (keys_wait.empty() && (!key_went || e.type != SDL_EVENT_KEY_DOWN)) {
    if (words && of_menu) return true; // the space bar chooses in a menu, and writes too: that is for nobody, also when it comes a step later
    if (!words) {
      const bool down = e.type == SDL_EVENT_KEY_DOWN;
      of_menu = down && keys_are == KeysAre::AMenus;
      if (down) may_write = !is_a_chord(e.key);
      return key_went = key_went || (down && (keys_are != KeysAre::Written || !may_write)), false;
    }
    if (!key_went || std::exchange(may_write, false)) return false; // it goes with its key
  }
  if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat) return let_go = true; // of one that is held no others are kept: they would go on after the finger is up
  if (keys_wait.size() < 1000) keys_wait.push_back({e, words && e.text.text ? e.text.text : ""});
  return true;
}
struct Click {
  Uint64 at = 0; ///< when the button went down
  float x = 0, y = 0;
  bool still = false; ///< and the mouse has not gone further since than a hand slips
};
Click last, before;
/// How much larger than usual that window is drawn, in the measure that the mouse is told in.
double drawn_in(SDL_WindowID id) {
  SDL_Window* w = SDL_GetWindowFromID(id);
  const float scale = w ? SDL_GetWindowDisplayScale(w) : 0, density = w ? SDL_GetWindowPixelDensity(w) : 0;
  return scale > 0 && density > 0 ? std::max(1.0, double(scale / density)) : 1;
}
/// Of what goes on to the window now, as its steps see it: one button at a time.
void count_clicks(const SDL_Event& e) {
  const auto near = [](const Click& c, float x, float y, SDL_WindowID in) { return std::hypot(c.x - x, c.y - y) <= may_slip * drawn_in(in); };
  if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) before = last, last = {e.button.timestamp, e.button.x, e.button.y, e.button.button == SDL_BUTTON_LEFT};
  else if (e.type == SDL_EVENT_MOUSE_MOTION && e.motion.state) last.still = last.still && near(last, e.motion.x, e.motion.y, e.motion.windowID);
  else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP) last.still = last.still && near(last, e.button.x, e.button.y, e.button.windowID);
}
} // namespace
bool clicked_twice() {
  const bool yes = before.still && last.still && double(last.at - before.at) <= twice_within() * 1e6 && std::hypot(last.x - before.x, last.y - before.y) <= may_slip * larger();
  if (yes) last.still = false; // a third begins anew
  return yes;
}
bool clicked_still() { return last.still; }
void one_key_a_step(KeysAre now) { keys_are = now; }
namespace {
/// Whose a key is that waited: of whichever of our windows has the keyboard now. The key before it may have handed that on, as Escape does
/// in a further window, and the one that it was pressed in would do nothing with it any more. 0 is the first one, where nobody sees it.
SDL_WindowID of_now(SDL_WindowID was) {
  const SDL_WindowID has = Beside::id_with_keys();
  if (has ? was == has : !Beside::is(was)) return was;
  if (has) return has;
  SDL_Window* const first = SDL_GetKeyboardFocus();
  return first && !Beside::is(SDL_GetWindowID(first)) ? SDL_GetWindowID(first) : 0;
}
} // namespace
void keys_go_on() {
  if (SDL_HasEvent(SDL_EVENT_KEY_DOWN)) return; // nobody has looked at the one before them: after a slow picture several steps are taken at once
  key_went = false;
  static std::map<SDL_Scancode, SDL_WindowID> went_to; // where a key was pressed for, there it is let go
  for (Waiting& w : std::exchange(keys_wait, {})) {
    if (w.e.type == SDL_EVENT_KEY_DOWN) w.e.key.windowID = went_to[w.e.key.scancode] = of_now(w.e.key.windowID);
    if (w.e.type == SDL_EVENT_KEY_UP)
      if (const auto it = went_to.extract(w.e.key.scancode)) w.e.key.windowID = it.mapped();
    if (w.e.type == SDL_EVENT_TEXT_INPUT) {
      w.e.text.windowID = of_now(w.e.text.windowID);
      words_given.push_back(std::move(w.words)), w.e.text.text = words_given.back().c_str();
      if (words_given.size() > 1000) words_given.pop_front();
    }
    SDL_PushEvent(&w.e);
  }
}
void mouse_goes_on() {
  // After a slow picture several steps are taken before anybody looks at the events again: each would let one more button go on, and of
  // two clicks the release of the first and the press of the second would come together. Then it was never let go.
  if (SDL_HasEvents(SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_WHEEL)) return;
  button_went = false;
  for (SDL_Event& e : std::exchange(mouse_waits, {})) SDL_PushEvent(&e); // each comes by the filter again, and may wait once more
}

namespace {
/// Zengine takes no step for a window that is hidden, and goes by SDL's events for that. While a further window of ours still stands
/// there the program is not done: so Zengine is told that the first one is back. It is not, and SDL draws nothing in one that is
/// hidden: only the steps go on. Once there is no further window any more, the terminal asks for it to be hidden again (Terminal::update).
void goes_on(SDL_WindowID first) {
  if (!Beside::any_up()) return;
  SDL_Event e{};
  e.type = SDL_EVENT_WINDOW_RESTORED, e.window.windowID = first;
  SDL_PushEvent(&e);
}
bool SDLCALL change_event(void*, SDL_Event* e) {
  if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) {
    if (e->key.scancode == SDL_SCANCODE_F1) e->key.scancode = SDL_Scancode(f1_as);
    if (e->key.scancode == SDL_SCANCODE_F11) e->key.scancode = SDL_Scancode(f11_as);
    if (e->key.scancode == SDL_SCANCODE_F12) e->key.scancode = SDL_Scancode(f12_as);
  }
  if (the_panel && step_by_step && key_has_to_wait(*e)) return the_panel->news(), false; // at rest no step would come for it
  if (Beside::takes(*e)) return false; // it is of another window of ours, and SDL would give it to the first
  if (the_panel && step_by_step && mouse_has_to_wait(*e)) return the_panel->news(), false; // at rest no step would come for it
  count_clicks(*e);
  // A window that rests has to draw itself anew in another size.
  if (the_panel && (e->type == SDL_EVENT_WINDOW_RESIZED || e->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || e->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED || e->type == SDL_EVENT_WINDOW_EXPOSED)) the_panel->news();
  if (the_panel && e->type == SDL_EVENT_WINDOW_HIDDEN) the_panel->went(), goes_on(e->window.windowID); // each other window of ours has been asked about above
  if (closing_hides && (e->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED || (e->type == SDL_EVENT_QUIT && !quit_is_the_systems()))) {
    if (the_panel) the_panel->put_away();
    return false;
  }
  return true;
}
} // namespace

void take_all_keys(bool panel) {
  closing_hides = step_by_step = panel;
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

bool write_text(const std::filesystem::path& file, std::string text) {
#if defined(_WIN32)
  for (std::size_t i = 0; (i = text.find('\n', i)) != std::string::npos; i += 2) text.insert(i, 1, '\r');
#endif
  return write_whole(file, text);
}

zen::Rectangle place_on(const zen::Rectangle& room, const Opening& how) {
  const double w = std::round(room.width * std::clamp(how.width, 1, 100) / 100), h = std::round(room.height * std::clamp(how.height, 1, 100) / 100);
  const double x = how.at == "left" ? 0 : how.at == "right" ? room.width - w : std::round((room.width - w) / 2);
  const double y = how.at == "top" ? 0 : how.at == "bottom" ? room.height - h : std::round((room.height - h) / 2);
  return {room.x + x, room.y + y, w, h};
}

void in_order(std::vector<zen::Rectangle>& screens) {
  std::ranges::sort(screens, [](const zen::Rectangle& a, const zen::Rectangle& b) { return a.x != b.x ? a.x < b.x : a.y < b.y; });
}
int numbered(const std::string& screen, std::size_t many) { return screen.size() == 1 && screen[0] >= '1' && std::size_t(screen[0] - '0') <= many ? screen[0] - '1' : -1; }

zen::Key key_with(char letter, zen::Key usual) {
  const SDL_Scancode at = SDL_GetScancodeFromKey(SDL_Keycode(letter), nullptr);
  return at == SDL_SCANCODE_UNKNOWN ? usual : zen::Key(at); // both are numbered as USB does it
}

bool alt_is_held() { return (SDL_GetModState() & SDL_KMOD_ALT) != 0; }

std::vector<ScreenIs> screens_said(bool* are) {
  *are = false;
  std::vector<ScreenIs> out;
  if (Place::here().told.empty()) return out;
  std::ifstream in(Place::here().told.parent_path() / "screens.txt"); // "0 0 1920 1080 100 DEL40F4-1", each a row
  for (std::string row; std::getline(in, row);) {
    std::stringstream parts(row);
    ScreenIs s;
    if (!(parts >> s.all.x >> s.all.y >> s.all.width >> s.all.height >> s.scale >> s.monitor)) continue;
    s.scale /= 100, s.room = s.all, s.room.height -= 48 * s.scale;
    out.push_back(std::move(s));
  }
  std::ranges::sort(out, [](const ScreenIs& a, const ScreenIs& b) { return a.all.x != b.all.x ? a.all.x < b.all.x : a.all.y < b.all.y; });
  return *are = !out.empty(), out;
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
