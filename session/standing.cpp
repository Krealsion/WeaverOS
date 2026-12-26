// Where an application's window stands on the screens: where it stood last, and in the middle of the one that the person is on
// where it never stood or that screen is gone. It is never larger than that. What a window lies over or under is not said here:
// that is the terminal's (terminal/layers.hpp), which has the front when something is opened.

#include "desk.hpp"
#include "session.hpp"
#include "small.hpp"
#include "system.hpp"

#include <zengine/kept.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

namespace living {

namespace {
constexpr int title_to_hold = 120; ///< as much of a title as a hand needs to move the window by it

std::int64_t whole_at(const zen::Kept& map, const char* name) {
  const zen::Kept* v = map.find(name);
  return v ? std::clamp<std::int64_t>(v->as_whole().value_or(0), -100000, 100000) : 0;
}
} // namespace

bool Piece::out_of_sight() const {
  SDL_Window* const w = window ? SDL_GetWindowFromID(window) : nullptr;
  return screen->hidden() || (w && (SDL_GetWindowFlags(w) & SDL_WINDOW_HIDDEN)); // the terminal put it away with all others
}

void Session::look_for_windows() {
  if (_options.headless) return;
  if (const auto text = read_file(_options.home / "windows.json"))
    if (const auto all = zen::Kept::from_text(*text); all && all->map())
      for (const auto& [name, at] : *all->map())
        if (at.map()) {
          if (whole_at(at, "width") > 0) _windows_stood[name] = {int(whole_at(at, "x")), int(whole_at(at, "y")), int(whole_at(at, "width")), int(whole_at(at, "height"))};
          if (const zen::Kept* away = at.find("away"); away && away->as_bool().value_or(false)) _windows_away.insert(name);
        }
  SDL_AddEventWatch(comes_up, this);
}
void Session::look_no_more() {
  SDL_RemoveEventWatch(comes_up, this);
  remember_windows();
}

/// Zengine makes a window unseen, and shows it once all is ready: SDL says so just before it can be seen.
bool SDLCALL Session::comes_up(void* me, SDL_Event* e) {
  if (e->type != SDL_EVENT_WINDOW_SHOWN) return true;
  Session& s = *static_cast<Session*>(me);
  SDL_Event asks{};
  asks.type = SDL_EVENT_WINDOW_EXPOSED, asks.window.windowID = e->window.windowID;
  for (auto& p : s._pieces)
    if (!p->window && p->screen->take(asks)) p->window = e->window.windowID, s.place(*p); // it takes no other window's
  return true;
}

void Session::place(Piece& p) {
  SDL_Window* const w = SDL_GetWindowFromID(p.window);
  if (!w || (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN)) return;
  int top = 0, left = 0, bottom = 0, right = 0;
  SDL_GetWindowBordersSize(w, &top, &left, &bottom, &right);
  SDL_Rect at{}, room{};
  SDL_GetWindowSize(w, &at.w, &at.h);

  const auto stood = _windows_stood.find(p.name);
  bool there = false; // the screen that it stood on
  if (stood != _windows_stood.end()) {
    at.x = stood->second.x, at.y = stood->second.y;
    if (SDL_GetWindowFlags(w) & SDL_WINDOW_RESIZABLE) at.w = std::max(64, stood->second.w), at.h = std::max(64, stood->second.h);
    const SDL_Rect title{at.x, at.y - top, at.w, std::max(top, 24)};
    int n = 0;
    SDL_DisplayID* const all = SDL_GetDisplays(&n);
    for (int i = 0; all && i < n && !there; ++i) {
      SDL_Rect seen{};
      there = SDL_GetDisplayUsableBounds(all[i], &room) && SDL_GetRectIntersection(&title, &room, &seen) && seen.w >= std::min(title_to_hold, at.w) && seen.h * 2 >= title.h;
    }
    SDL_free(all);
  }
  if (!there) {
    SDL_Point here{};
    float x = 0, y = 0;
    if (!person_is_at(&here.x, &here.y)) SDL_GetGlobalMouseState(&x, &y), here = {int(x), int(y)};
    if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForPoint(&here), &room)) return;
  }
  // As a whole, with its frame; one that keeps its shape as it is made smaller is drawn whole.
  const double fits = std::min({1.0, double(room.w - left - right) / at.w, double(room.h - top - bottom) / at.h});
  if (fits < 1 && (SDL_GetWindowFlags(w) & SDL_WINDOW_RESIZABLE)) at.w = std::min(at.w, room.w - left - right), at.h = std::min(at.h, room.h - top - bottom);
  else if (fits < 1) at.w = int(at.w * fits), at.h = int(at.h * fits);
  if (!there) {
    at.x = room.x + (room.w - at.w - left - right) / 2 + left, at.y = room.y + (room.h - at.h - top - bottom) / 2 + top;
    // Two that open for the first time do not hide one another.
    const auto taken = [&] {
      return std::ranges::any_of(_pieces, [&](const auto& other) {
        SDL_Window* const o = other->window && other->window != p.window && !other->out_of_sight() ? SDL_GetWindowFromID(other->window) : nullptr;
        int ox = 0, oy = 0;
        return o && SDL_GetWindowPosition(o, &ox, &oy) && std::abs(ox - at.x) < 12 && std::abs(oy - top - (at.y - top)) < 12;
      });
    };
    for (int step = std::max(24, top); taken() && at.x + at.w + step + right <= room.x + room.w && at.y + at.h + step + bottom <= room.y + room.h;) at.x += step, at.y += step;
  }
  SDL_SetWindowSize(w, at.w, at.h), SDL_SetWindowPosition(w, at.x, at.y);
}

void Session::look_at_windows() {
  bool other = false;
  for (const auto& p : _pieces) {
    // Before it asked for a window nobody can have put that away: it is still as it was the last time.
    if (p->screen->wished() && p->screen->hidden() != _windows_away.contains(p->name)) p->screen->hidden() ? void(_windows_away.insert(p->name)) : void(_windows_away.erase(p->name)), other = true;
    SDL_Window* const w = p->window ? SDL_GetWindowFromID(p->window) : nullptr;
    if (!w || (SDL_GetWindowFlags(w) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN))) continue;
    Stood is;
    SDL_GetWindowPosition(w, &is.x, &is.y), SDL_GetWindowSize(w, &is.w, &is.h);
    if (std::exchange(p->stood, is) != is) continue; // a hand is still at it
    if (const auto [at, fresh] = _windows_stood.try_emplace(p->name, is); fresh || at->second != is) at->second = is, other = true;
  }
  if (other) _windows_anew = true, remember_windows();
}
void Session::remember_windows() {
  if (!std::exchange(_windows_anew, false)) return;
  zen::Kept all(zen::Kept::Map{});
  for (const auto& [name, at] : _windows_stood) {
    zen::Kept row(zen::Kept::Map{});
    row["x"] = at.x, row["y"] = at.y, row["width"] = at.w, row["height"] = at.h;
    if (_windows_away.contains(name)) row["away"] = true;
    all[name] = std::move(row);
  }
  for (const std::string& name : _windows_away)
    if (!_windows_stood.contains(name)) all[name] = zen::Kept::Map{{"away", zen::Kept(true)}}; // put away before it stood still anywhere
  (void)write_file(_options.home / "windows.json", all.to_text());
}

msg::Windows Session::windows() const {
  msg::Windows out;
  for (const auto& p : _pieces) {
    SDL_Window* const w = p->window ? SDL_GetWindowFromID(p->window) : nullptr;
    const auto number = w ? reinterpret_cast<std::intptr_t>(SDL_GetPointerProperty(SDL_GetWindowProperties(w), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr)) : 0;
    out.all.push_back({p->name, w ? SDL_GetWindowTitle(w) : p->screen->hidden() ? p->title : "", number, p->screen->hidden()});
  }
  return out;
}

void Desk::does(const msg::LookWindows&, loom::Mail& mail) { (void)mail.answer(_s->windows()); }

} // namespace living
