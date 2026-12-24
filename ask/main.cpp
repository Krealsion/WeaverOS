// weaveros-ask: the session's dialog on Linux, in a program of its own. The session starts it for one question, says that
// on the socket it is given as its third file, and hears the answer there and nowhere else (session/dialog_linux.cpp).
// Started by hand it has no such socket, and does nothing.
//
// It is no window of the session's, as SDL has one display, one queue and one thread for all windows of a process: a
// session without windows could show none, and one that a piece holds up could not be answered.
//
// What it says, one word or two each: `up`; `pressed <the number of a button>`; `put off`; `a program`, which pressed and
// was not heard; `cannot <why>`. That it ends without one of the last is no answer.

#include "hands.hpp"
#include "sheet.hpp"

#include <painter.hpp>
#include <zengine/assets.hpp>
#include <zengine/kept.hpp>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <utility>

namespace {

constexpr int door = 3;
void say(const std::string& words) { (void)!::send(door, words.data(), words.size(), MSG_NOSIGNAL); }
int cannot(const std::string& why) { return say("cannot " + why), 1; }

std::string text_at(const zen::Kept& row, const char* name) {
  const zen::Kept* v = row.find(name);
  return v && v->as_text() ? *v->as_text() : std::string{};
}

/// A session that was started where there is no display, over ssh say, or before the person signed in, finds the one they
/// have now: their desktop says it to their systemd. So does one whose display is gone, as after an ssh that brought one
/// along, or a desktop that was begun anew. Whether that is another than the one there was.
bool find_display() {
  bool another = false;
  FILE* said = ::popen("systemctl --user show-environment 2>/dev/null", "re");
  if (!said) return false;
  char line[4096];
  while (std::fgets(line, sizeof line, said)) {
    std::string words = line;
    while (!words.empty() && words.back() == '\n') words.pop_back();
    const std::size_t at = words.find('=');
    for (const char* name : {"WAYLAND_DISPLAY", "DISPLAY", "XAUTHORITY", "XDG_CURRENT_DESKTOP", "XDG_SESSION_TYPE"})
      if (at != std::string::npos && words.compare(0, at, name) == 0) {
        const char* had = std::getenv(name);
        another |= had == nullptr || words.substr(at + 1) != had;
        ::setenv(name, words.c_str() + at + 1, 1);
      }
  }
  ::pclose(said);
  return another;
}

/// The desktop's own word that somebody is asked, where there is one: also for who looks elsewhere, or hears what is read
/// to them.
void notify(const std::string& title, const std::string& words) {
  std::string plain;
  for (const char c : words) plain += c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : std::string(1, c);
  const char* const args[] = {"notify-send", "--app-name=WeaverOS", "--expire-time=10000", "--", title.c_str(), plain.c_str(), nullptr};
  pid_t id = 0;
  if (::posix_spawnp(&id, args[0], nullptr, nullptr, const_cast<char* const*>(args), environ) == 0) ::signal(SIGCHLD, SIG_IGN);
}

/// The window, and the sheet in it. Its sizes: points, in which the sheet is laid out; the window's own; and pixels.
class Window {
public:
  Window(const ask::Question& q, std::string key, int id, bool programs) : _sheet(q), _key(std::move(key)), _id(id), _title(q.title), _says(q.instruction + "\n" + q.content), _programs(programs) {
    if (const char* told = std::getenv("WEAVEROS_ASK_TOLD")) _told = told;
  }
  ~Window() {
    _painter.reset();
    if (_renderer) SDL_DestroyRenderer(_renderer);
    if (_window) SDL_DestroyWindow(_window);
  }

  bool open(std::string* why) {
    if (!_programs) _hands.emplace();
    const auto no = [&](const char* what) { return *why = std::string(what) + ": " + SDL_GetError(), false; };
    if (!(_window = SDL_CreateWindow(_title.c_str(), int(ask::Sheet::wide), 480, SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_ALWAYS_ON_TOP)))
      return no("the window could not be opened");
    // Drawn by the processor, as it is a few words and has to be there where a graphics card or its driver is not. For a
    // window on Wayland SDL wants the latter all the same, and Mesa has one that needs no card.
    SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION, std::strcmp(SDL_GetCurrentVideoDriver(), "x11") == 0 ? "0" : nullptr);
    if (!(_renderer = SDL_CreateRenderer(_window, SDL_SOFTWARE_RENDERER))) return no("the window could not be drawn in");
    SDL_SetRenderVSync(_renderer, 0); // it draws when something is another, and waits for no screen, which may be off
    _painter = std::make_unique<zen::Painter>(_renderer);
    fit();
    SDL_ShowWindow(_window), SDL_RaiseWindow(_window), SDL_FlashWindow(_window, SDL_FLASH_UNTIL_FOCUSED);
    return true;
  }

  /// Until it is answered, or nobody wants to know any more.
  std::string run() {
    _sheet.appeared(now());
    bool said_up = false, was_ready = false;
    int programs = 0;
    while (true) {
      SDL_Event e;
      if (SDL_WaitEventTimeout(&e, was_ready ? 100 : 30)) do {
          if (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) return "put off";
          if (e.type == SDL_EVENT_QUIT && !SDL_HasEvent(SDL_EVENT_WINDOW_CLOSE_REQUESTED)) return "cannot the display it was on is gone"; // and nobody closed it
          heard(e);
        } while (SDL_PollEvent(&e));
      if (_hands && _hands->dropped() > programs) {
        programs = _hands->dropped();
        say("a program");
        _sheet.not_a_person("A program pressed that, and neither a keyboard nor a mouse of this machine: it was not taken. If it was you, from another "
                            "machine or by keys on the screen, start the session with --dialog-takes-programs.");
        fit(), _drawn = false;
      }
      pollfd p{door, POLLIN, 0};
      if (::poll(&p, 1, 0) > 0) return {}; // the session went, or it was decided another way
      if (const auto id = _sheet.chosen()) return *id == ask::cancel ? "put off" : std::format("pressed {}", *id);
      if (const bool ready = _sheet.ready(now()) && _sheet.hears_keys(now()); ready != was_ready) was_ready = ready, _drawn = false;
      if (!_drawn) draw();
      if (!std::exchange(said_up, true)) say("up");
    }
  }

private:
  static double now() { return double(SDL_GetTicksNS()) / 1e9; }

  void look() {
    int w = 0, h = 0;
    SDL_GetRenderOutputSize(_renderer, &w, &h);
    if (const float s = SDL_GetWindowDisplayScale(_window); s > 0) _scale = s;
    if (const float d = SDL_GetWindowPixelDensity(_window); d > 0) _density = d;
    _sheet.arrange(zen::Vector2(w, h) / _scale);
    _drawn = false;
  }
  /// As large as its words want it, and no larger than the screen.
  void fit() {
    look();
    const double point = _scale / _density; // of the window's own measure
    SDL_Rect room{0, 0, 1024, 768};
    SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(_window), &room);
    const double width = std::min(ask::Sheet::wide, (room.w - 24) / point), height = std::min(_sheet.wants(width), (room.h - 64) / point);
    SDL_SetWindowMinimumSize(_window, int(std::min(320.0, width) * point), int(std::min(280.0, height) * point));
    const int w = int(std::ceil(width * point)), h = int(std::ceil(height * point));
    SDL_SetWindowSize(_window, w, h);
    // In the middle at first, and whole on the screen later too. On Wayland that is the desktop's to do.
    int x = room.x + (room.w - w) / 2, y = room.y + (room.h - h) / 2;
    if (!(SDL_GetWindowFlags(_window) & SDL_WINDOW_HIDDEN)) {
      SDL_GetWindowPosition(_window, &x, &y);
      x = std::clamp(x, room.x, std::max(room.x, room.x + room.w - w)), y = std::clamp(y, room.y, std::max(room.y, room.y + room.h - h));
    }
    SDL_SetWindowPosition(_window, x, y);
    SDL_SyncWindow(_window);
    look();
  }

  void heard(const SDL_Event& e) {
    const auto at = [&](float x, float y) { return zen::Vector2(x, y) * _density / _scale; };
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN: {
      using K = ask::Key;
      const K k = e.key.key == SDLK_TAB          ? e.key.mod & SDL_KMOD_SHIFT ? K::Before : K::Next
                  : e.key.key == SDLK_DOWN       ? K::Down
                  : e.key.key == SDLK_UP         ? K::Up
                  : e.key.key == SDLK_PAGEDOWN   ? K::PageDown
                  : e.key.key == SDLK_PAGEUP     ? K::PageUp
                  : e.key.key == SDLK_ESCAPE     ? K::Escape
                  : e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER || e.key.key == SDLK_SPACE ? K::Press
                                                 : K::Other;
      _sheet.key(k, e.key.repeat, now());
      break;
    }
    case SDL_EVENT_MOUSE_MOTION: _sheet.mouse(at(e.motion.x, e.motion.y)); break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: _sheet.mouse({-1, -1}); break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
      if (e.button.button == SDL_BUTTON_LEFT) _sheet.button(e.type == SDL_EVENT_MOUSE_BUTTON_DOWN, at(e.button.x, e.button.y), now());
      break;
    case SDL_EVENT_MOUSE_WHEEL: _sheet.wheel(e.wheel.y, now()); break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: _sheet.focused(now()); break;
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED: fit(); break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: look(); break;
    case SDL_EVENT_WINDOW_EXPOSED: case SDL_EVENT_RENDER_TARGETS_RESET: break;
    default: return;
    }
    _drawn = false;
  }

  void draw() {
    int w = 0, h = 0;
    SDL_GetRenderOutputSize(_renderer, &w, &h);
    zen::Graphics g(zen::Vector2(w, h) / _scale, &_assets);
    _sheet.draw(g, now());
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255), SDL_RenderClear(_renderer);
    _painter->new_frame();
    _painter->paint(zen::read_ink(g.take_ink()), {_scale, 0, 0, _scale, 0, 0}, {0, 0, double(w), double(h)}, _assets, false);
    SDL_RenderPresent(_renderer);
    const bool before = _sheet.seen_whole();
    _sheet.shown(now());
    _drawn = before == _sheet.seen_whole(); // else what allows is there now, and is drawn so
    if (!_told.empty()) tell();
  }

  /// For a check, which sees no window: what is shown, and where, in the window's own measure. It is told, and says nothing.
  void tell() const {
    zen::Kept all(zen::Kept::Map{});
    all["pid"] = std::int64_t(::getpid()), all["key"] = _key, all["says"] = _says, all["question"] = std::int64_t(_id), all["driver"] = SDL_GetCurrentVideoDriver(), all["scale"] = _scale;
    all["ready"] = _sheet.ready(now()) && _sheet.hears_keys(now()), all["whole"] = _sheet.seen_whole(), all["focus"] = std::int64_t(_sheet.focus());
    int w = 0, h = 0;
    SDL_GetWindowSize(_window, &w, &h);
    all["width"] = std::int64_t(w), all["height"] = std::int64_t(h);
    zen::Kept boxes(zen::Kept::List{});
    for (const auto& b : _sheet.boxes()) {
      zen::Kept row(zen::Kept::Map{});
      const double point = _scale / _density;
      row["id"] = std::int64_t(b.id), row["words"] = b.big, row["may"] = _sheet.may(b.id);
      row["x"] = b.where.x * point, row["y"] = b.where.y * point, row["w"] = b.where.width * point, row["h"] = b.where.height * point;
      boxes.push(std::move(row));
    }
    all["buttons"] = std::move(boxes);
    { std::ofstream(_told + ".new", std::ios::binary) << all.to_text(); }
    std::error_code bad;
    std::filesystem::rename(_told + ".new", _told, bad);
  }

  ask::Sheet _sheet;
  std::string _key;
  int _id;
  std::string _title, _says, _told;
  bool _programs, _drawn = false;
  double _scale = 1, _density = 1;
  SDL_Window* _window = nullptr;
  SDL_Renderer* _renderer = nullptr;
  std::unique_ptr<zen::Painter> _painter;
  std::optional<ask::Hands> _hands;
  zen::Assets _assets;
};

} // namespace

int main(int, char**) {
  // Nothing that is started from here has it: it could answer, and as long as it is open the session waits for an answer,
  // though this one were gone.
  (void)::fcntl(door, F_SETFD, FD_CLOEXEC);
  std::string words(1 << 20, '\0');
  const ssize_t n = ::recv(door, words.data(), words.size(), 0);
  if (n <= 0) return std::fprintf(stderr, "weaveros-ask: the session starts this when it has a question for you\n"), 2;
  words.resize(std::size_t(n));
  const auto asked = zen::Kept::from_text(words);
  if (!asked) return cannot("the question did not read");
  ask::Question q{text_at(*asked, "title"), text_at(*asked, "instruction"), text_at(*asked, "content"), {}, text_at(*asked, "later")};
  if (const zen::Kept* rows = asked->find("choices"); rows && rows->list())
    for (const zen::Kept& row : *rows->list())
      if (const zen::Kept* id = row.find("id")) q.choices.push_back({int(id->as_whole().value_or(0)), text_at(row, "words"), !text_at(row, "allows").empty()});

  bool looked = !std::getenv("WAYLAND_DISPLAY") && !std::getenv("DISPLAY");
  if (looked) (void)find_display();
  // Wayland first, where there is one: there no other program presses in this window, reads it or covers it.
  const char* wanted = std::getenv("SDL_VIDEO_DRIVER");
  if (wanted && *wanted && std::strcmp(wanted, "wayland") != 0 && std::strcmp(wanted, "x11") != 0)
    return cannot(std::format("SDL_VIDEO_DRIVER is \"{}\" where the session was started, and nobody sees a window there", wanted));
  SDL_SetAppMetadata("WeaverOS asks you", nullptr, "weaveros-ask");
  SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1"); // a question that waits keeps no screen on
  const zen::Kept* id = asked->find("question");
  std::string why;
  do {
    why.clear();
    for (const std::string driver : {"wayland", "x11"}) {
      if (wanted && *wanted && driver != wanted) continue;
      SDL_SetHint(SDL_HINT_VIDEO_DRIVER, driver.c_str());
      const auto no = [&](const std::string& what) { why += (why.empty() ? "" : "; ") + driver + ": " + what; };
      if (!SDL_Init(SDL_INIT_VIDEO)) {
        no(SDL_GetError());
        continue;
      }
      std::string wrong;
      int screens = 0;
      SDL_free(SDL_GetDisplays(&screens));
      if (screens == 0) wrong = "it has no screen now";
      else {
        Window window(q, text_at(*asked, "key"), id ? int(id->as_whole().value_or(0)) : 0, !text_at(*asked, "programs").empty());
        if (window.open(&wrong)) {
          notify(q.title, text_at(*asked, "notify"));
          // Said before the window goes, and not after: Xlib may end the program there, as SDL wakes itself by a word to its
          // window over a second connection, which the server may come to when that window is no more.
          if (const std::string last = window.run(); !last.empty()) say(last);
          wrong.clear();
        }
      }
      SDL_Quit();
      if (wrong.empty()) return 0;
      no(wrong);
    }
  } while (!std::exchange(looked, true) && find_display()); // what it was told may be of a display that is gone
  return cannot("there is no display that it can open (" + why + ")");
}
