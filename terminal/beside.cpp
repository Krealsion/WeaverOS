#include "beside.hpp"
#include "window.hpp"

#include <zengine/assets.hpp>
#include <zengine/bitmap.hpp>
#include <zengine/graphics.hpp>

#include <painter.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <utility>

namespace terminal {

using namespace zen;

namespace {
/// Events may come on a thread that is not the window's, and go to whoever has that window.
struct All {
  std::mutex m;
  std::vector<Beside*> windows;
  Beside* keys = nullptr;
  std::function<void()> news;
};
All& all() {
  static All a;
  return a;
}
} // namespace

struct Beside::Impl {
  explicit Impl(Beside* b, Assets* a) : assets(a), ui(&b->theme, a) {}
  Assets* assets;
  Interface ui;
  SDL_Window* window = nullptr;
  SDL_Renderer* renderer = nullptr;
  std::unique_ptr<Painter> painter;
  std::string wrong;
  std::vector<Event> came;  ///< under the lock of `all`
  bool other_size = true, close = false, lost = false, went = false; ///< and these
  Uint64 went_at = 0;
  Input raw, left;
  bool stirred = false, over = false, whole = false;
  std::string ink;
  Uint64 until = 0; ///< by SDL's clock
  std::int64_t shown = 0;
  int cursor = 0;
  SDL_Cursor* cursors[6] = {};

  Vector2 size() const {
    int w = 0, h = 0;
    SDL_GetRenderOutputSize(renderer, &w, &h);
    return {double(std::max(1, w)), double(std::max(1, h))};
  }
  double density() const {
    const float d = window ? SDL_GetWindowPixelDensity(window) : 1;
    return d > 0 ? d : 1;
  }
  void hear(const SDL_Event& e) {
    using Kind = Event::Kind;
    const double k = density();
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
      came.push_back({e.key.repeat ? Kind::KeyAgain : Kind::KeyDown, std::int64_t(e.key.scancode), {}, {}});
      if (e.key.scancode == SDL_SCANCODE_V && (e.key.mod & SDL_KMOD_CTRL))
        if (char* words = SDL_GetClipboardText()) came.push_back({Kind::Pasted, 0, {}, words}), SDL_free(words);
      break;
    case SDL_EVENT_KEY_UP: came.push_back({Kind::KeyUp, std::int64_t(e.key.scancode), {}, {}}); break;
    case SDL_EVENT_TEXT_INPUT: came.push_back({Kind::Typed, 0, {}, e.text.text}); break;
    case SDL_EVENT_MOUSE_MOTION:
      if (!came.empty() && came.back().kind == Kind::MouseMove) came.pop_back(); // one a frame is enough
      came.push_back({Kind::MouseMove, 0, Vector2(e.motion.x, e.motion.y) * k, {}});
      break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: came.push_back({e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? Kind::MouseDown : Kind::MouseUp, e.button.button - 1, Vector2(e.button.x, e.button.y) * k, {}}); break;
    case SDL_EVENT_MOUSE_WHEEL: came.push_back({Kind::Wheel, 0, Vector2(-e.wheel.x, e.wheel.y) * (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1), {}}); break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: came.push_back({Kind::MouseAway, 0, {}, {}}); break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: came.push_back({Kind::Unfocused, 0, {}, {}}); break;
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED: close = true; break;
    case SDL_EVENT_WINDOW_MOVED:
    case SDL_EVENT_WINDOW_RESIZED: went = true, went_at = SDL_GetTicks(), other_size = true; break;
    case SDL_EVENT_RENDER_TARGETS_RESET:
    case SDL_EVENT_RENDER_DEVICE_RESET: lost = true; break;
    default: other_size = true; // its size, its screen, or that it is in sight again
    }
  }
};

Beside::Beside(const std::string& title, const Rectangle& at, bool full, Assets* assets) : _(std::make_unique<Impl>(this, assets)) {
  _->window = SDL_CreateWindow(title.c_str(), std::max(1, int(at.width)), std::max(1, int(at.height)), SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | (full ? SDL_WINDOW_BORDERLESS : SDL_WindowFlags{0}));
  _->renderer = _->window ? SDL_CreateRenderer(_->window, nullptr) : nullptr;
  if (!_->renderer) {
    _->wrong = SDL_GetError();
    return;
  }
  // The first window keeps the pace. Would each wait for its own screen, three would take three frames.
  SDL_SetRenderVSync(_->renderer, 0);
  _->painter = std::make_unique<Painter>(_->renderer);
  {
    std::lock_guard lock(all().m);
    all().windows.push_back(this);
  }
  to(at, full);
  SDL_ShowWindow(_->window);
  SDL_StartTextInput(_->window); // a letter is a mark in most of its parts, and words in some
}
Beside::~Beside() {
  {
    std::lock_guard lock(all().m);
    std::erase(all().windows, this);
    if (all().keys == this) all().keys = nullptr;
  }
  for (SDL_Cursor* c : _->cursors)
    if (c) SDL_DestroyCursor(c);
  _->painter.reset();
  if (_->renderer) SDL_DestroyRenderer(_->renderer);
  if (_->window) SDL_DestroyWindow(_->window);
}
const std::string& Beside::wrong() const { return _->wrong; }
Interface& Beside::ui() { return _->ui; }
const Input& Beside::input() const { return _->raw; }
bool Beside::stirred() const { return _->stirred; }
bool Beside::hovered() const { return _->over; }
unsigned Beside::id() const { return _->window ? SDL_GetWindowID(_->window) : 0; }
std::int64_t Beside::shown() const { return _->shown; }

void Beside::begin(double dt) {
  std::vector<Event> now;
  bool lost = false;
  {
    std::lock_guard lock(all().m);
    now.swap(_->came), lost = std::exchange(_->lost, false);
    // What the mouse does after a button waits for the next step, as in the first window (window.cpp).
    const auto button = std::ranges::find_if(now, [](const Event& e) { return e.kind == Event::Kind::MouseDown || e.kind == Event::Kind::MouseUp; });
    if (button != now.end()) {
      const auto waits = std::stable_partition(button + 1, now.end(), [](const Event& e) {
        return e.kind != Event::Kind::MouseDown && e.kind != Event::Kind::MouseUp && e.kind != Event::Kind::MouseMove && e.kind != Event::Kind::MouseAway && e.kind != Event::Kind::Wheel;
      });
      _->came.assign(std::make_move_iterator(waits), std::make_move_iterator(now.end())), now.erase(waits, now.end());
    }
  }
  if (lost) _->painter = std::make_unique<Painter>(_->renderer), _->ink.clear(); // its textures went with the device
  _->stirred = !now.empty();
  if (_->stirred) stirs();
  for (const Event& e : now) {
    if (e.kind == Event::Kind::MouseAway) _->over = false;
    else if (e.kind == Event::Kind::MouseMove || e.kind == Event::Kind::MouseDown) _->over = true;
  }
  _->raw.step(dt, now), _->left.step(dt, now);
  (void)_->raw.typed();
  _->ui.handle(_->raw, _->left);
}

void Beside::stirs() { _->until = SDL_GetTicks() + 1500; } // what the mouse rests at says what it is within that time
void Beside::end(double dt) {
  if (!_->renderer) return;
  bool anew = false;
  {
    std::lock_guard lock(all().m);
    anew = std::exchange(_->other_size, false);
  }
  if (anew) stirs();
  if (SDL_GetTicks() >= _->until) return;
  const Vector2 size = _->size();
  _->ui.lay_out(size, dt);
  Graphics g(size, _->assets);
  g.clear(theme.ground);
  g.next_band();
  _->ui.draw(g);
  if (const auto copied = _->ui.take_copied()) SDL_SetClipboardText(copied->c_str());
  if (const int now = _->over ? std::clamp(int(_->ui.cursor()), 0, 5) : _->cursor; now != _->cursor) {
    static constexpr SDL_SystemCursor shapes[] = {SDL_SYSTEM_CURSOR_DEFAULT, SDL_SYSTEM_CURSOR_POINTER, SDL_SYSTEM_CURSOR_TEXT, SDL_SYSTEM_CURSOR_CROSSHAIR, SDL_SYSTEM_CURSOR_EW_RESIZE, SDL_SYSTEM_CURSOR_NS_RESIZE};
    if (!_->cursors[now]) _->cursors[now] = SDL_CreateSystemCursor(shapes[now]);
    SDL_SetCursor(_->cursors[now]), _->cursor = now;
  }
  std::string ink = g.take_ink();
  if (!anew && ink == _->ink) return;
  _->ink = std::move(ink), ++_->shown;
  SDL_SetRenderDrawColor(_->renderer, 0, 0, 0, 255);
  SDL_RenderClear(_->renderer);
  _->painter->new_frame();
  _->painter->paint(read_ink(_->ink), {1, 0, 0, 1, 0, 0}, {0, 0, size.x, size.y}, *_->assets, false);
  SDL_RenderPresent(_->renderer);
}

void Beside::title(const std::string& words) {
  if (_->window && words != SDL_GetWindowTitle(_->window)) SDL_SetWindowTitle(_->window, words.c_str());
}
void Beside::dress() {
  if (_->window) dress_frame(_->window, theme.ground, theme.text);
}
void Beside::rests_at(std::function<Rectangle(const Rectangle&, std::optional<Moves>, std::optional<Moves>)> where) {
  if (!_->window) return;
  when_moved(_->window, [w = _->window, where = std::move(where)](const Rectangle& hand, std::optional<Moves> x, std::optional<Moves> y) {
    const Sides rim = unseen_of(w); // what nobody sees of a frame stands at no edge
    const Rectangle at = where({hand.x + rim.left, hand.y + rim.top, hand.width - rim.across(), hand.height - rim.down()}, x, y);
    return Rectangle{at.x - rim.left, at.y - rim.top, at.width + rim.across(), at.height + rim.down()};
  });
}
void Beside::to(const Rectangle& at, bool full) {
  if (!_->window) return;
  if (full != _->whole) SDL_SetWindowBordered(_->window, !full), _->whole = full;
  // What is to be seen of it stands there, with its frame.
  int top = 0, left = 0, bottom = 0, right = 0;
  const Sides rim = full ? Sides{} : unseen_of(_->window);
  if (!full) SDL_GetWindowBordersSize(_->window, &top, &left, &bottom, &right);
  SDL_SetWindowSize(_->window, std::max(1, int(at.width + rim.across()) - left - right), std::max(1, int(at.height + rim.down()) - top - bottom));
  SDL_SetWindowPosition(_->window, int(at.x - rim.left) + left, int(at.y - rim.top) + top);
  SDL_SyncWindow(_->window);
  std::lock_guard lock(all().m);
  _->went = false, _->other_size = true;
}
std::uintptr_t Beside::number() const {
  return _->window ? reinterpret_cast<std::uintptr_t>(SDL_GetPointerProperty(SDL_GetWindowProperties(_->window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr)) : 0;
}
void Beside::raise() {
  if (tried) with_keys(this);
  if (_->window) SDL_RaiseWindow(_->window);
}
Rectangle Beside::box() const {
  int x = 0, y = 0, w = 0, h = 0, top = 0, left = 0, bottom = 0, right = 0;
  if (!_->window) return {};
  SDL_GetWindowPosition(_->window, &x, &y), SDL_GetWindowSize(_->window, &w, &h);
  if (_->whole) return {double(x), double(y), double(w), double(h)};
  SDL_GetWindowBordersSize(_->window, &top, &left, &bottom, &right);
  const Sides rim = unseen_of(_->window);
  return {x - left + rim.left, y - top + rim.top, w + left + right - rim.across(), h + top + bottom - rim.down()};
}
bool Beside::moved() {
  std::lock_guard lock(all().m);
  return _->went && SDL_GetTicks() - _->went_at > 400 ? (_->went = false, true) : false;
}
bool Beside::asked_to_close() {
  std::lock_guard lock(all().m);
  return std::exchange(_->close, false);
}
std::string Beside::picture() const {
  if (!_->renderer) return {};
  const Vector2 size = _->size();
  SDL_Texture* paper = SDL_CreateTexture(_->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, int(size.x), int(size.y));
  if (!paper) return {};
  SDL_SetRenderTarget(_->renderer, paper);
  SDL_SetRenderDrawColor(_->renderer, 0, 0, 0, 255), SDL_RenderClear(_->renderer);
  _->painter->paint(read_ink(_->ink), {1, 0, 0, 1, 0, 0}, {0, 0, size.x, size.y}, *_->assets, false);
  SDL_FlushRenderer(_->renderer);
  SDL_Surface* s = SDL_RenderReadPixels(_->renderer, nullptr);
  SDL_Surface* rgba = s ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32) : nullptr;
  SDL_SetRenderTarget(_->renderer, nullptr);
  std::string out;
  if (rgba) {
    Bitmap all_of_it(rgba->w, rgba->h);
    for (int y = 0; y < rgba->h; ++y) {
      const auto* row = static_cast<const std::uint8_t*>(rgba->pixels) + y * rgba->pitch;
      std::copy(row, row + rgba->w * 4, all_of_it.pixels.begin() + std::ptrdiff_t(y) * rgba->w * 4);
    }
    for (std::size_t i = 3; i < all_of_it.pixels.size(); i += 4) all_of_it.pixels[i] = 255;
    out = write_png(all_of_it);
  }
  SDL_DestroySurface(rgba), SDL_DestroySurface(s), SDL_DestroyTexture(paper);
  return out;
}

Beside* Beside::with_keys() {
  std::lock_guard lock(all().m);
  return all().keys;
}
/// As the system says it to a window that loses the keyboard: all that is held down in it counts as let go, for the letting go is
/// heard in the other one.
void Beside::with_keys(Beside* b) {
  bool first = false;
  {
    std::lock_guard lock(all().m);
    Beside* const was = std::exchange(all().keys, b);
    if (was == b) return;
    if (was) was->_->came.push_back({Event::Kind::Unfocused, 0, {}, {}});
    first = !was;
  }
  if (!first) return;
  SDL_Window** const every = SDL_GetWindows(nullptr);
  for (int i = 0; every && every[i]; ++i)
    if (const SDL_WindowID id = SDL_GetWindowID(every[i]); !is(id)) {
      SDL_Event e{};
      e.type = SDL_EVENT_WINDOW_FOCUS_LOST, e.window.windowID = id;
      SDL_PushEvent(&e);
    }
  SDL_free(every);
}
void Beside::keys_to(unsigned id) {
  Beside* to = nullptr;
  {
    std::lock_guard lock(all().m);
    const auto at = std::ranges::find_if(all().windows, [&](const Beside* b) { return id && b->id() == id; });
    if (at != all().windows.end()) to = *at;
  }
  with_keys(to);
}
unsigned Beside::id_with_keys() {
  const Beside* const b = with_keys();
  return b ? b->id() : 0;
}
bool Beside::in_sight() const { return _->window && !(SDL_GetWindowFlags(_->window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)); }
bool Beside::any_up() {
  std::lock_guard lock(all().m);
  return std::ranges::any_of(all().windows, [](const Beside* b) { return b->_->window && !(SDL_GetWindowFlags(b->_->window) & SDL_WINDOW_HIDDEN); });
}
bool Beside::is(unsigned id) {
  std::lock_guard lock(all().m);
  return std::ranges::any_of(all().windows, [&](const Beside* b) { return b->id() == id; });
}
void Beside::on_news(std::function<void()> what) {
  std::lock_guard lock(all().m);
  all().news = std::move(what);
}
bool Beside::takes(const SDL_Event& e) {
  std::function<void()> news;
  {
    std::lock_guard lock(all().m);
    if (all().windows.empty()) return false;
    SDL_Window* const of = SDL_GetWindowFromEvent(&e);
    const auto at = std::ranges::find_if(all().windows, [&](const Beside* b) { return of && b->_->window == of; });
    const bool gained = e.type == SDL_EVENT_WINDOW_FOCUS_GAINED && !tried, gone = e.type == SDL_EVENT_WINDOW_FOCUS_LOST && !tried; // where nobody sees it only the check says so
    if (at == all().windows.end()) {
      if (gained) all().keys = nullptr; // it is the first one's now
      return false;
    }
    if (gained) all().keys = *at;
    else if (gone && all().keys == *at) all().keys = nullptr;
    (*at)->_->hear(e);
    news = all().news;
  }
  if (news) news();
  return true;
}

} // namespace terminal
