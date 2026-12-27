#include "beside.hpp"
#include "window.hpp"
#include "keys.hpp"
#include "layers.hpp"
#include "place.hpp"
#include "sign.hpp"
#include "way_back.hpp"

#include <small.hpp>
#include <zengine/assets.hpp>
#include <zengine/bitmap.hpp>
#include <zengine/kept.hpp>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellscalingapi.h>
#include <dwmapi.h>

#include <lm.h>
#include <objbase.h>
#include <shellapi.h>

#include <algorithm>
#include <cwctype>
#include <format>
#include <fstream>
#include <mutex>
#include <thread>
#include <deque>
#include <sstream>
#include <map>
#include <optional>
#include <utility>

#include <SDL3/SDL.h>

namespace terminal {

namespace {
std::function<zen::Rectangle()> the_panel_box; ///< the first window's

constexpr UINT show_yourself = WM_APP + 1, quit_yourself = WM_APP + 2, can_be_seen = WM_APP + 3, look_at_the_sign = WM_APP + 4;
constexpr int the_hotkey = 1;

/// One name for each data folder, so that a terminal tried out in another is another terminal.
std::wstring class_of(const std::filesystem::path& data) {
  std::wstring where = std::filesystem::weakly_canonical(data).wstring();
  std::ranges::transform(where, where.begin(), [](wchar_t c) { return std::towlower(c); });
  return std::format(L"WeaverOS terminal {:016x}", std::hash<std::wstring>{}(where));
}
HWND other_of(const std::filesystem::path& data) { return ::FindWindowExW(HWND_MESSAGE, nullptr, class_of(data).c_str(), nullptr); }
} // namespace

bool show_the_other(const std::filesystem::path& data, bool as_hotkey) {
  const HWND other = other_of(data);
  if (!other) return false;
  DWORD process = 0;
  ::GetWindowThreadProcessId(other, &process);
  ::AllowSetForegroundWindow(process); // the person started this one, so it may hand the front on
  return ::PostMessageW(other, show_yourself, as_hotkey, 0) != FALSE;
}

std::filesystem::path the_other(const std::filesystem::path& data) {
  DWORD process = 0;
  if (const HWND other = other_of(data)) ::GetWindowThreadProcessId(other, &process);
  const HANDLE p = process ? ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process) : nullptr;
  if (!p) return {};
  wchar_t file[4096] = {};
  DWORD n = 4096;
  const BOOL ok = ::QueryFullProcessImageNameW(p, 0, file, &n);
  ::CloseHandle(p);
  return ok ? std::filesystem::path(file) : std::filesystem::path();
}

bool quit_the_other(const std::filesystem::path& data, double seconds) {
  const HWND other = other_of(data);
  if (!other) return true;
  DWORD process = 0;
  ::GetWindowThreadProcessId(other, &process);
  const HANDLE p = ::OpenProcess(SYNCHRONIZE, FALSE, process);
  (void)::PostMessageW(other, quit_yourself, 0, 0);
  // Its files are free once the process is over, which is a little after its window is gone.
  const bool gone = p && ::WaitForSingleObject(p, DWORD(seconds * 1000)) == WAIT_OBJECT_0;
  if (p) ::CloseHandle(p);
  return gone;
}

struct Panel::Impl {
  /// What came of starting root's window; its own, as Windows' prompt may outlast this one.
  struct Rooting {
    std::mutex m;
    std::string wrong;
  };
  std::shared_ptr<Rooting> root = std::make_shared<Rooting>();
  std::wstring name, title;
  HWND ear = nullptr, window = nullptr;
  bool tried = false;
  std::function<void()> news;
  std::deque<std::string> typed; ///< by a check; SDL holds on to the letters until they are read
  SDL_WindowID to = 0; ///< the window that a check's mouse is in; its keys go where the program thinks they are
  bool away = false, quit = false, unseen = false, enter_was_down = false;
  ULONGLONG came_up = 0;
  int times = 0;
  /// The window is being brought up or put away. A key that is pressed until one can see it was pressed because it took so long, and is dropped.
  bool turning = false;
  DWORD turned_from = 0, turned = 0; ///< when that began, and when it could last be seen, as Windows counts for its messages
  Opening how;
  std::unique_ptr<Layers> layers;
  std::mutex calling; // the two below
  std::string called;
  bool called_anew = false;
  std::unique_ptr<Sign> sign;
  struct Way { ///< how it is had back, as the tour says it: of the window's own thread
    std::string words;
    zen::Color ground, text, rim;
  } way;
  std::unique_ptr<WayBack> way_back;

  static LRESULT CALLBACK hear(HWND w, UINT m, WPARAM a, LPARAM b) {
    auto* self = reinterpret_cast<Impl*>(::GetWindowLongPtrW(w, GWLP_USERDATA));
    if (self && self->news && (m == WM_HOTKEY || m == show_yourself || m == quit_yourself)) self->news();
    if (self && m == can_be_seen) return self->has_turned(), 0;
    if (self && m == look_at_the_sign) return self->look_at_sign(), 0;
    if (self && m == WM_HOTKEY) return self->pressed(), 0;
    if (self && m == show_yourself) return a ? self->pressed() : void(self->show()), 0;
    if (self && m == quit_yourself) return self->asked_to_quit(), 0;
    if (self && self->tried && m == WM_COPYDATA) return self->take(*reinterpret_cast<const COPYDATASTRUCT*>(b)), TRUE;
    return ::DefWindowProcW(w, m, a, b);
  }

  /// What a check types: words, or "<scancode> <down> <again> <modifiers>"; or does with the mouse: "<x> <y> <down>".
  void take(const COPYDATASTRUCT& d) {
    const std::string said(static_cast<const char*>(d.lpData), d.cbData);
    SDL_Event e{};
    if (d.dwData == 1) {
      typed.push_back(said);
      if (typed.size() > 1000) typed.pop_front();
      e.type = SDL_EVENT_TEXT_INPUT, e.text.windowID = Beside::id_with_keys(), e.text.text = typed.back().c_str();
    } else if (d.dwData == 5) { // who has the keys, as far as Windows would know
      return layers->front_is(Layers::Window(std::strtoull(said.c_str(), nullptr, 10)));
    } else if (d.dwData == 4) { // from now on the keys and the mouse are for this one; 0: the first
      to = SDL_WindowID(std::strtoul(said.c_str(), nullptr, 10));
      return Beside::keys_to(to);
    } else if (d.dwData == 3) {
      float x = 0, y = 0;
      int down = -1, which = SDL_BUTTON_LEFT;
      std::istringstream parts(said);
      parts >> x >> y >> down;
      if (int other = 0; parts >> other) which = other;
      SDL_Window** const every = SDL_GetWindows(nullptr);
      SDL_WindowID w = to;
      for (int i = 0; !w && every && every[i]; ++i)
        if (!Beside::is(SDL_GetWindowID(every[i]))) w = SDL_GetWindowID(every[i]);
      SDL_free(every);
      e.type = SDL_EVENT_MOUSE_MOTION, e.motion.windowID = w, e.motion.x = x, e.motion.y = y;
      if (down >= 0) SDL_PushEvent(&e), e = {}, e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP, e.button.windowID = w, e.button.button = Uint8(which), e.button.down = down != 0, e.button.x = x, e.button.y = y;
    } else {
      int code = 0, down = 0, again = 0, with = 0;
      std::istringstream(said) >> code >> down >> again >> with;
      e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
      e.key.windowID = Beside::id_with_keys(), e.key.scancode = SDL_Scancode(code), e.key.down = down != 0, e.key.repeat = again != 0, e.key.mod = SDL_Keymod(with);
    }
    SDL_PushEvent(&e);
  }

  /// The window Zengine made for this program, once it has.
  HWND the_window() {
    if (window && ::IsWindow(window)) return window;
    window = nullptr;
    ::EnumThreadWindows(::GetCurrentThreadId(), [](HWND w, LPARAM me) -> BOOL {
      wchar_t said[200] = {};
      ::GetWindowTextW(w, said, 200);
      auto& self = *reinterpret_cast<Impl*>(me);
      if (self.title != said) return TRUE;
      self.window = w;
      return FALSE;
    }, reinterpret_cast<LPARAM>(this));
    return window;
  }
  /// Windows may take long over the sign, and never when one waits for it. So a check says how long, in milliseconds. One that says
  /// nothing has none: all who ask Windows for such a window wait for one another, and the person at this PC may be one of them.
  static bool held_by_a_check() {
    int ms = -1;
    std::ifstream(Place::here().told.parent_path() / "sign.txt") >> ms;
    if (ms > 0) ::Sleep(DWORD(std::min(ms, 60'000)));
    return ms >= 0;
  }
  void look_at_sign() {
    std::string words;
    bool anew = false;
    {
      std::lock_guard lock(calling);
      words = called, anew = std::exchange(called_anew, false);
    }
    const bool there = !the_window() || ::IsWindowVisible(window);
    if (way.words.empty() || there) way_back ? way_back->goes() : void();
    else {
      if (!way_back) way_back = std::make_unique<WayBack>([this] { show(); });
      RECT r{};
      ::GetWindowRect(window, &r);
      way_back->stands(way.words, {double(r.left + r.right) / 2, double(r.top + r.bottom) / 2}, way.ground, way.text, way.rim);
    }
    if (there) return sign ? sign->goes() : void();
    if (!sign) sign = std::make_unique<Sign>([ear = ear] { (void)::PostMessageW(ear, show_yourself, 0, 0); }, tried ? held_by_a_check : nullptr); // before there is an alert: it may take a while
    words.empty() ? sign->goes() : sign->stands(words, anew);
  }
  bool in_front() { return the_window() && ::IsWindowVisible(window) && ::GetForegroundWindow() == window; }
  /// Root's window lies over this one, and goes with it.
  static bool root_in_front() {
    wchar_t what[40] = {};
    const HWND w = ::GetForegroundWindow();
    return w && ::GetClassNameW(w, what, 40) > 0 && std::wstring(what) == L"weaveros-root";
  }
  /// A window out of sight takes no step, and would never get to it. So it is shown, but beyond every screen, until it has ended or come_up().
  void asked_to_quit() {
    quit = true;
    if (!the_window() || ::IsWindowVisible(window)) return;
    unseen = true;
    ::SetWindowPos(window, nullptr, -20000, -20000, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
  }
  /// Whether one who looks at the screen sees it: it is up, and other programs' windows lie over less than half of it. Where
  /// the keyboard is does not count, as it may be in another window of ours, or on another screen. An application of the session's
  /// that lies over the desk belongs to it, but for one that leaves nothing of it to be seen.
  bool in_sight() {
    if (!the_window() || unseen || !::IsWindowVisible(window) || ::IsIconic(window)) return false;
    // The desk has the keys as soon as somebody clicks a corner of it, and stays below: only what is seen of it counts there.
    if ((in_front() && !layers->is_desk()) || root_in_front()) return true;
    RECT r{};
    ::GetWindowRect(window, &r);
    constexpr int each_way = 6;
    int ours = 0, all = 0;
    for (int i = 0; i < each_way * each_way; ++i) {
      const POINT at{r.left + (r.right - r.left) * (2 * (i % each_way) + 1) / (2 * each_way), r.top + (r.bottom - r.top) * (2 * (i / each_way) + 1) / (2 * each_way)};
      if (!::MonitorFromPoint(at, MONITOR_DEFAULTTONULL)) continue;
      ++all, ours += layers->belongs(Layers::Window(::GetAncestor(::WindowFromPoint(at), GA_ROOT)));
    }
    return 2 * ours > all;
  }
  /// The hotkey. One change at a time, however often it is pressed and however late this hears of it.
  void pressed() {
    const DWORD at = DWORD(::GetMessageTime());
    if (turning && LONG(at - turned_from) < 5000) return; // also one from before it began; and one that never came to an end does not hold the key for good
    if (turned && LONG(at - turned) < 0) return;
    toggle();
  }
  void turns() { turning = true, turned_from = ::GetTickCount(); }
  void has_turned() { turning = false, turned = ::GetTickCount(); }
  void toggle() {
    if (!in_sight()) return void(show());
    away = true, turns();
  }
  bool show() {
    POINT mouse{};
    ::GetCursorPos(&mouse);
    return show_over(mouse);
  }
  bool show_over(POINT here) {
    if (!the_window()) return false;
    put_at(on_which(here));
    raise();
    away = unseen = false, came_up = ::GetTickCount64(), ++times;
    if (sign) sign->goes();
    if (way_back) way_back->goes();
    turns();
    enter_was_down = ::GetAsyncKeyState(VK_RETURN) < 0;
    return true;
  }
  /// The keys, and no more: a desk stays below what lies over it.
  void raise() {
    const Layers::Quiet quiet;
    if (tried) layers->front_is(reinterpret_cast<Layers::Window>(window));
    ::SetForegroundWindow(window);
  }
  static std::vector<zen::Rectangle> screens() {
    std::vector<zen::Rectangle> all;
    ::EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR, HDC, LPRECT r, LPARAM to) -> BOOL {
      reinterpret_cast<std::vector<zen::Rectangle>*>(to)->push_back({double(r->left), double(r->top), double(r->right - r->left), double(r->bottom - r->top)});
      return TRUE;
    }, reinterpret_cast<LPARAM>(&all));
    in_order(all);
    return all;
  }
  /// A point on the screen that the person set, or this one.
  POINT on_which(POINT here) const {
    const auto all = screens();
    if (const int n = numbered(how.screen, all.size()); n >= 0) return {LONG(all[std::size_t(n)].center().x), LONG(all[std::size_t(n)].center().y)};
    return how.screen == "mouse" ? here : POINT{0, 0}; // which is the main one's corner, wherever the others are
  }
  void put_at(POINT here) {
    MONITORINFO screen{sizeof screen};
    ::GetMonitorInfoW(::MonitorFromPoint(here, MONITOR_DEFAULTTOPRIMARY), &screen);
    if (how.full) {
      const RECT& all = screen.rcMonitor;
      const auto lay = [&](UINT how) { ::SetWindowPos(window, HWND_NOTOPMOST, all.left, all.top, all.right - all.left, all.bottom - all.top, SWP_NOACTIVATE | how); };
      layers->desk(nullptr), lay(0); // it may have been a strip, which lies over all
      layers->desk(window), layers->fetch(), lay(SWP_NOZORDER | SWP_SHOWWINDOW);
      return;
    }
    if (layers->is_desk()) layers->desk(nullptr), ::SetWindowPos(window, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); // or Windows takes it for one that lies over all already, if somebody asked that of the desk
    const RECT& r = screen.rcWork; // the taskbar stays in sight
    const zen::Rectangle at = place_on({double(r.left), double(r.top), double(r.right - r.left), double(r.bottom - r.top)}, how);
    ::SetWindowPos(window, how.above ? HWND_TOPMOST : HWND_NOTOPMOST, int(at.x), int(at.y), int(at.width), int(at.height), SWP_SHOWWINDOW);
  }
};

Panel::Panel(const std::filesystem::path& data, std::string title, bool tried) : _(std::make_unique<Impl>()) {
  _->name = class_of(data), _->title = zen::detail::path_of(title).wstring(), _->tried = tried;
  // It rests nearly always, and somebody waits for it when it does not: it goes before what works for long, as a build does.
  (void)::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
  _->layers = std::make_unique<Layers>(tried, [this] { news(); });
  WNDCLASSW c{};
  c.lpfnWndProc = Impl::hear, c.hInstance = ::GetModuleHandleW(nullptr), c.lpszClassName = _->name.c_str();
  ::RegisterClassW(&c);
  _->ear = ::CreateWindowExW(0, _->name.c_str(), L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
  if (_->ear) ::SetWindowLongPtrW(_->ear, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(_.get()));
  hear_closing(this);
  the_panel_box = [this] { return box(); };
}
void Panel::on_news(std::function<void()> what) { _->news = std::move(what); }
void Panel::news() {
  if (_->news) _->news();
}
void Panel::put_away() {
  _->away = true;
  if (_->news) _->news();
}

Panel::~Panel() {
  hear_closing(nullptr), the_panel_box = nullptr;
  if (_->ear) ::DestroyWindow(_->ear); // its hotkey goes with it
  ::UnregisterClassW(_->name.c_str(), ::GetModuleHandleW(nullptr));
}

std::string Panel::hotkey(const std::string& keys) {
  ::UnregisterHotKey(_->ear, the_hotkey);
  UINT with = MOD_NOREPEAT, key = 0;
  std::stringstream all(keys);
  for (std::string part; std::getline(all, part, '+');) {
    std::ranges::transform(part, part.begin(), [](char c) { return char(std::tolower(std::uint8_t(c))); });
    if (part == "ctrl") with |= MOD_CONTROL;
    else if (part == "alt") with |= MOD_ALT;
    else if (part == "shift") with |= MOD_SHIFT;
    else if (part == "win") with |= MOD_WIN;
    else if (part == "space") key = VK_SPACE;
    else if (part == "backtick" || part == "`") key = VK_OEM_3;
    else if (part.size() == 1 && std::isalnum(std::uint8_t(part[0]))) key = UINT(std::toupper(part[0]));
    else if (part.size() > 1 && part[0] == 'f' && std::atoi(part.c_str() + 1) >= 1 && std::atoi(part.c_str() + 1) <= 24) key = VK_F1 + UINT(std::atoi(part.c_str() + 1)) - 1;
    else return "'" + keys + "' is no hotkey: Ctrl, Alt, Shift or Win with a letter, a digit, F1 to F24, Space or backtick";
  }
  if (!key || with == MOD_NOREPEAT) return "'" + keys + "' is no hotkey: it wants Ctrl, Alt, Shift or Win, and a key";
  if (!::RegisterHotKey(_->ear, the_hotkey, with, key)) return "the hotkey " + keys + " is another program's";
  return {};
}
void Panel::opens(const Opening& how) {
  if (std::exchange(_->how, how) == how || !_->the_window() || !::IsWindowVisible(_->window)) return;
  RECT r{};
  ::GetWindowRect(_->window, &r);
  _->put_at(_->on_which({(r.left + r.right) / 2, (r.top + r.bottom) / 2}));
}
bool Panel::show() { return _->show(); }
bool Panel::show_at(std::int64_t x, std::int64_t y) { return _->show_over({LONG(x), LONG(y)}); }
void Panel::where(std::int64_t* x, std::int64_t* y) {
  RECT r{};
  if (_->the_window()) ::GetWindowRect(_->window, &r);
  *x = (r.left + r.right) / 2, *y = (r.top + r.bottom) / 2;
}
std::vector<zen::Rectangle> Panel::screens() const { return Impl::screens(); }
std::string Panel::picture() const {
  const HWND w = _->the_window();
  RECT r{};
  if (!w || !::GetWindowRect(w, &r) || r.right <= r.left || r.bottom <= r.top) return {};
  zen::Bitmap out(r.right - r.left, r.bottom - r.top);
  const HDC screen = ::GetDC(nullptr), mine = ::CreateCompatibleDC(screen);
  const HBITMAP held = ::CreateCompatibleBitmap(screen, out.width, out.height);
  const HGDIOBJ before = ::SelectObject(mine, held);
  constexpr UINT all_of_it = 2; // PW_RENDERFULLCONTENT: also what the graphics card draws
  BITMAPINFO how{};
  how.bmiHeader = {sizeof(BITMAPINFOHEADER), out.width, -out.height, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
  const bool ok = ::PrintWindow(w, mine, all_of_it) && ::GetDIBits(mine, held, 0, UINT(out.height), out.pixels.data(), &how, DIB_RGB_COLORS) == out.height;
  ::SelectObject(mine, before), ::DeleteObject(held), ::DeleteDC(mine), ::ReleaseDC(nullptr, screen);
  if (!ok) return {};
  for (std::size_t i = 0; i + 3 < out.pixels.size(); i += 4) std::swap(out.pixels[i], out.pixels[i + 2]), out.pixels[i + 3] = 255;
  return zen::write_png(out);
}
bool Panel::to_hide(bool all) {
  if (!std::exchange(_->away, false)) return false;
  if (all && _->layers->is_desk()) _->layers->put_away();
  return true;
}
Layers& Panel::layers() { return *_->layers; }
bool Panel::to_quit() { return std::exchange(_->quit, false); }
void Panel::come_up() {
  if (_->unseen) (void)_->show();
}
void Panel::look() {
  if (_->enter_was_down) _->enter_was_down = ::GetAsyncKeyState(VK_RETURN) < 0;
  // It is drawn at the end of this step, and this is read after that: behind every key that was pressed before.
  if (_->turning && !_->away && ::IsWindowVisible(_->the_window())) (void)::PostMessageW(_->ear, can_be_seen, 0, 0);
}
void Panel::went() { _->has_turned(), (void)::PostMessageW(_->ear, look_at_the_sign, 0, 0); }
void Panel::calls(const std::string& words, bool anew) {
  {
    std::lock_guard lock(_->calling);
    _->called = words, _->called_anew = _->called_anew || anew;
  }
  (void)::PostMessageW(_->ear, look_at_the_sign, 0, 0);
}
void Panel::way_back(const std::string& words, const zen::Color& ground, const zen::Color& text, const zen::Color& rim) {
  _->way = {words, ground, text, rim};
  if (words.empty() && _->way_back) _->way_back->goes();
}
int Panel::times_up() const { return _->times; }
bool Panel::lies_over() { return true; }
void before_windows(bool) {
  // SDL keeps a click to itself that brings the keys into a window. From a game back to the desk each would have to be made twice.
  SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
}
std::vector<ScreenIs> screens_now() {
  bool said = false;
  if (auto all = screens_said(&said); said) return all;
  std::vector<ScreenIs> out;
  ::EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM to) -> BOOL {
    MONITORINFOEXW info{};
    info.cbSize = sizeof info;
    if (!::GetMonitorInfoW(m, &info)) return TRUE;
    const auto box = [](const RECT& r) { return zen::Rectangle{double(r.left), double(r.top), double(r.right - r.left), double(r.bottom - r.top)}; };
    ScreenIs s{box(info.rcMonitor), box(info.rcWork), 1, {}};
    UINT x = 96, y = 96;
    if (SUCCEEDED(::GetDpiForMonitor(m, MDT_EFFECTIVE_DPI, &x, &y))) s.scale = double(x) / 96;
    // "\\?\DISPLAY#DEL40F4#5&2c2a9f&0&UID4353#{...}": its make, and which one at which socket.
    DISPLAY_DEVICEW which{};
    which.cb = sizeof which;
    if (::EnumDisplayDevicesW(info.szDevice, 0, &which, EDD_GET_DEVICE_INTERFACE_NAME)) {
      std::string id;
      for (const wchar_t* c = which.DeviceID; *c; ++c) id += *c < 128 ? char(*c) : '-';
      const std::size_t make = id.find('#'), one = id.find('#', make + 1), end = id.find('#', one + 1);
      if (end != std::string::npos) s.monitor = id.substr(make + 1, one - make - 1) + "-" + id.substr(id.rfind('&', end) + 1, end - id.rfind('&', end) - 1);
    }
    reinterpret_cast<std::vector<ScreenIs>*>(to)->push_back(std::move(s));
    return TRUE;
  }, reinterpret_cast<LPARAM>(&out));
  std::ranges::sort(out, [](const ScreenIs& a, const ScreenIs& b) { return a.all.x != b.all.x ? a.all.x < b.all.x : a.all.y < b.all.y; });
  return out;
}
bool Panel::is_up() const { return !_->the_window() || ::IsWindowVisible(_->window); }
void Panel::raise() {
  if (_->tried) Beside::keys_to(0);
  if (_->the_window() && ::IsWindowVisible(_->window)) _->raise(); // put away, it does not take the keys unseen
}
zen::Rectangle Panel::box() const {
  RECT r{};
  if (_->the_window()) ::GetWindowRect(_->window, &r);
  return {double(r.left), double(r.top), double(r.right - r.left), double(r.bottom - r.top)};
}
namespace {
HWND window_of(void* sdl) { return static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(static_cast<SDL_Window*>(sdl)), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr)); }
zen::Rectangle as_box(const RECT& r) { return {double(r.left), double(r.top), double(r.right - r.left), double(r.bottom - r.top)}; }
/// While Windows moves a window by its title, or by an edge, it asks at each step where it is to be.
struct Moving {
  WNDPROC before = nullptr;
  std::function<zen::Rectangle(const zen::Rectangle&, std::optional<Moves>, std::optional<Moves>)> rests;
  POINT hand{}; ///< where it took hold,
  RECT was{};   ///< and of what. Each step is worked out from there, so that nothing sticks
};
std::map<HWND, Moving>& moving() {
  static std::map<HWND, Moving> all;
  return all;
}
LRESULT CALLBACK hear_moving(HWND w, UINT m, WPARAM a, LPARAM b) {
  const auto at = moving().find(w);
  if (at == moving().end()) return ::DefWindowProcW(w, m, a, b);
  Moving& now = at->second;
  const WNDPROC before = now.before;
  if (m == WM_ENTERSIZEMOVE) ::GetCursorPos(&now.hand), ::GetWindowRect(w, &now.was);
  if ((m == WM_MOVING || m == WM_SIZING) && now.rests) {
    RECT& r = *reinterpret_cast<RECT*>(b);
    POINT here{};
    ::GetCursorPos(&here);
    const LONG dx = here.x - now.hand.x, dy = here.y - now.hand.y;
    const bool left = a == WMSZ_LEFT || a == WMSZ_TOPLEFT || a == WMSZ_BOTTOMLEFT, right = a == WMSZ_RIGHT || a == WMSZ_TOPRIGHT || a == WMSZ_BOTTOMRIGHT;
    const bool top = a == WMSZ_TOP || a == WMSZ_TOPLEFT || a == WMSZ_TOPRIGHT, bottom = a == WMSZ_BOTTOM || a == WMSZ_BOTTOMLEFT || a == WMSZ_BOTTOMRIGHT;
    std::optional<Moves> x = Moves::Both, y = Moves::Both;
    if (m == WM_MOVING) r = {now.was.left + dx, now.was.top + dy, now.was.right + dx, now.was.bottom + dy};
    else x = left ? std::optional(Moves::Low) : right ? std::optional(Moves::High) : std::nullopt, y = top ? std::optional(Moves::Low) : bottom ? std::optional(Moves::High) : std::nullopt;
    const zen::Rectangle at_last = now.rests(as_box(r), x, y);
    r = {LONG(std::lround(at_last.x)), LONG(std::lround(at_last.y)), LONG(std::lround(at_last.right())), LONG(std::lround(at_last.bottom()))};
    return TRUE;
  }
  if (m == WM_NCDESTROY) moving().erase(at), ::SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(before));
  return ::CallWindowProcW(before, w, m, a, b);
}
} // namespace
void when_moved(void* sdl, std::function<zen::Rectangle(const zen::Rectangle&, std::optional<Moves>, std::optional<Moves>)> rests) {
  const HWND w = window_of(sdl);
  if (!w) return;
  Moving& now = moving()[w];
  now.rests = std::move(rests);
  if (!now.before) now.before = reinterpret_cast<WNDPROC>(::SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(hear_moving)));
}
void dress_frame(void* sdl, const zen::Color& ground, const zen::Color& text) { dress_frame(reinterpret_cast<std::uintptr_t>(window_of(sdl)), ground, text); }
void dress_frame(std::uintptr_t window, const zen::Color& ground, const zen::Color& text) {
  const HWND w = reinterpret_cast<HWND>(window);
  if (!w) return;
  const auto as = [](const zen::Color& c) { return RGB(c.red, c.green, c.blue); };
  // By their numbers, as an older Windows has none of these, says so, and has its own frame then.
  const BOOL dark = ground.brightness() < 0.5;
  const COLORREF title = as(ground), words = as(text);
  (void)::DwmSetWindowAttribute(w, 20, &dark, sizeof dark), (void)::DwmSetWindowAttribute(w, 35, &title, sizeof title), (void)::DwmSetWindowAttribute(w, 36, &words, sizeof words);
}
zen::Sides unseen_of(void* sdl) {
  const HWND w = window_of(sdl);
  RECT all{}, seen{};
  if (!w || !::GetWindowRect(w, &all) || FAILED(::DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &seen, sizeof seen)) || seen.right <= seen.left) return {};
  return {double(seen.left - all.left), double(seen.top - all.top), double(all.right - seen.right), double(all.bottom - seen.bottom)};
}

/// Letters are as large to the eye on a screen of 150 % as on one of 100 %. The one that the window is on.
double twice_within() { return GetDoubleClickTime(); }
double larger() {
  static double was = 1;
  static ULONGLONG looked = 0;
  if (const ULONGLONG now = ::GetTickCount64(); looked && now - looked < 250) return was;
  else looked = now;
  bool said = false;
  const auto all = screens_said(&said);
  if (said) {
    if (const int n = the_panel_box ? screen_with(the_panel_box(), all) : -1; n >= 0) was = all[std::size_t(n)].scale;
    return was;
  }
  const zen::Rectangle at = the_panel_box ? the_panel_box() : zen::Rectangle{};
  if (at.width <= 0) return was;
  UINT x = 96, y = 96;
  if (SUCCEEDED(::GetDpiForMonitor(::MonitorFromPoint({LONG(at.center().x), LONG(at.center().y)}, MONITOR_DEFAULTTONEAREST), MDT_EFFECTIVE_DPI, &x, &y))) was = double(x) / 96;
  return was;
}
bool quit_is_the_systems() { return false; } // SDL says it of the last window that is closed
std::string Panel::root_trouble() {
  std::lock_guard lock(_->root->m);
  return std::exchange(_->root->wrong, {});
}

void Panel::open_root(const std::filesystem::path& beside, const std::string& pipe, std::int64_t session) {
  // With no prompt when a check drives it: that window has no more rights than the check, and a session as a
  // person's own is turns it away.
  const HWND over = _->the_window();
  std::wstring args = L"--pipe " + std::wstring(pipe.begin(), pipe.end()) + L" --session " + std::to_wstring(session) + L" --over " + std::to_wstring(reinterpret_cast<std::uintptr_t>(over));
  if (_->tried) args += L" --told \"" + Place::here().told.wstring() + L".root\"";
  std::thread([args, over, ask = !_->tried, file = (beside / L"parts" / L"weaveros-root.exe").wstring(), root = _->root] {
    (void)::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    SHELLEXECUTEINFOW how{sizeof how};
    how.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI, how.hwnd = over, how.lpVerb = ask ? L"runas" : L"open", how.lpFile = file.c_str(), how.lpParameters = args.c_str(), how.nShow = SW_SHOWNORMAL;
    if (::ShellExecuteExW(&how)) return;
    const DWORD bad = ::GetLastError();
    std::lock_guard lock(root->m);
    root->wrong = bad == ERROR_CANCELLED ? "Root was not opened: Windows was told no." : "Root's window could not be started: Windows' error " + std::to_string(bad);
  }).detach();
}

bool Panel::enter_counts() {
  return ::GetTickCount64() - _->came_up >= 300 && !_->enter_was_down;
}

std::string after_run() {
  const std::wstring all = ::GetCommandLineW();
  const std::size_t at = all.find(L"--run");
  const std::size_t from = at == std::wstring::npos ? at : all.find_first_not_of(L' ', at + 5);
  return from == std::wstring::npos ? std::string{} : zen::detail::utf8(std::filesystem::path(all.substr(from)));
}

// ---- where things are ----

const Place& Place::here() {
  static const Place place = [] {
    const auto env = [](const wchar_t* name) {
      wchar_t out[4096];
      const DWORD n = ::GetEnvironmentVariableW(name, out, 4096);
      return n > 0 && n < 4096 ? std::wstring(out, n) : std::wstring{};
    };
    Place p;
    const std::wstring data = env(L"WEAVEROS_DATA"), home = env(L"WEAVEROS_HOME");
    p.programs = std::filesystem::path(env(L"USERPROFILE"));
    p.data = data.empty() ? p.programs / ".weaveros" : std::filesystem::path(data);
    p.home = home.empty() ? p.data / "session" : std::filesystem::path(home);
    p.told = env(L"WEAVEROS_TERMINAL_TOLD");
    wchar_t me[4096] = {};
    ::GetModuleFileNameW(nullptr, me, 4096);
    p.file = me, p.beside = p.file.parent_path();
    // Handed out built, all of it is beside this; built here, the build says where the rest is.
    p.source = p.beside, p.session = p.beside / "session";
    if (const auto said = living::read_file(p.beside.parent_path() / "where-Release.json"))
      if (const auto all = zen::Kept::from_text(*said)) {
        const auto at = [&](const char* name, std::filesystem::path& to) {
          if (const zen::Kept* v = all->find(name); v && v->as_text()) to = zen::detail::path_of(*v->as_text()).make_preferred();
        };
        at("source", p.source), at("session", p.session);
      }
    return p;
  }();
  return place;
}

void delete_those_before() {
  namespace fs = std::filesystem;
  const Place& at = Place::here();
  std::error_code none;
  if (at.source == at.beside) return void(fs::remove_all(at.beside / "aside", none)); // where the installer puts one that is open
  bool one_runs = false;
  for (const auto& each : fs::directory_iterator(at.beside.parent_path() / "aside", none)) {
    std::error_code runs;
    fs::remove(each.path(), runs);
    one_runs |= bool(runs);
  }
  if (one_runs) return; // and may want what is beside it
  // Where they and this one's parts were at first.
  for (const auto& each : fs::directory_iterator(at.beside, none)) {
    const std::wstring name = each.path().filename().wstring();
    std::error_code runs;
    if (name.ends_with(L".exe") && (name.starts_with(L"weaveros-") || name.starts_with(L"weaveros.before-"))) fs::remove(each.path(), runs);
  }
}

const char* had_back() { return "Ctrl+Alt+W brings it back."; }
std::string called_here() {
  wchar_t name[256] = {}, folded[512] = {};
  DWORD n = 256;
  if (!::GetUserNameW(name, &n)) return {};
  // The whole name of the account, where it has one: of a Microsoft account the other is its first five letters.
  std::wstring whole = name;
  if (USER_INFO_10* about = nullptr; ::NetUserGetInfo(nullptr, name, 10, reinterpret_cast<BYTE**>(&about)) == NERR_Success && about) {
    if (about->usri10_full_name && *about->usri10_full_name) whole = about->usri10_full_name;
    ::NetApiBufferFree(about);
  }
  whole = whole.substr(0, whole.find(L' '));
  ::FoldStringW(MAP_COMPOSITE, whole.c_str(), -1, folded, 512); // each accent for itself, to be left out
  std::string out;
  for (const wchar_t* c = folded; *c; ++c)
    if (*c < 128 && (std::isalnum(int(*c)) || *c == L'-' || *c == L'_')) out += char(*c);
    else if (*c < 0x300 || *c > 0x36f) return {}; // in other letters than a name here may have
  return out;
}

std::filesystem::path python() {
  static std::filesystem::path found;
  if (!found.empty()) return found; // none is looked for again: one may have come since
  found = []() -> std::filesystem::path {
    wchar_t at[4096] = {};
    if (::SearchPathW(nullptr, L"python", L".exe", 4096, at, nullptr) == 0) return {};
    std::error_code none;
    if (std::filesystem::path(at).parent_path().filename() != L"WindowsApps" || std::filesystem::file_size(at, none) > 0) return at;
    // One of the Store's is a name for the real one, or for an offer of it: only running it tells.
    std::wstring line = L"\"" + std::wstring(at) + L"\" -c \"\"";
    STARTUPINFOW how{sizeof how};
    PROCESS_INFORMATION made{};
    if (!::CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &how, &made)) return {};
    DWORD code = 1;
    if (::WaitForSingleObject(made.hProcess, 3000) == WAIT_OBJECT_0) ::GetExitCodeProcess(made.hProcess, &code);
    ::CloseHandle(made.hThread), ::CloseHandle(made.hProcess);
    return code == 0 ? std::filesystem::path(at) : std::filesystem::path{};
  }();
  return found;
}

unsigned long own_process() { return ::GetCurrentProcessId(); }
void first_size(int* wide, int* tall) { *wide = ::GetSystemMetrics(SM_CXSCREEN), *tall = ::GetSystemMetrics(SM_CYSCREEN) * 2 / 5; }
std::string open_text(const std::filesystem::path& file) {
  const auto done = reinterpret_cast<INT_PTR>(::ShellExecuteW(nullptr, L"open", file.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
  if (done > 32) return {};
  // Nothing opens a .txt by itself here: Windows' own editor is there all the same.
  const auto plain = reinterpret_cast<INT_PTR>(::ShellExecuteW(nullptr, L"open", L"notepad.exe", (L"\"" + file.wstring() + L"\"").c_str(), nullptr, SW_SHOWNORMAL));
  return plain > 32 ? std::string{} : std::format("Windows opened nothing for it: error {}", done);
}
std::string show_in_folder(const std::filesystem::path& file) {
  // Its name has no quote in it, as Windows takes none in one.
  std::filesystem::path whole = file;
  whole.make_preferred();
  if (whole.native().find(L'"') != std::wstring::npos) return "that is no name of a file";
  const auto done = reinterpret_cast<INT_PTR>(::ShellExecuteW(nullptr, L"open", L"explorer.exe", (L"/select,\"" + whole.wstring() + L"\"").c_str(), nullptr, SW_SHOWNORMAL));
  return done > 32 ? std::string{} : std::format("Windows opened no folder for it: error {}", done);
}
std::string begin_apart(const std::vector<std::string>& words) {
  // The last is a program's own line (`--run`), which goes as it is.
  std::wstring line = L"\"" + Place::here().file.wstring() + L"\"";
  for (const std::string& each : words) line += L" " + zen::detail::path_of(each).wstring();
  STARTUPINFOW how{sizeof how};
  PROCESS_INFORMATION made{};
  if (!::CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &how, &made)) return std::format("Windows' error {}", ::GetLastError());
  ::CloseHandle(made.hThread), ::CloseHandle(made.hProcess);
  return {};
}

unsigned long begin_program(const std::filesystem::path& program, const std::vector<std::pair<std::string, std::string>>& with, std::string* why) {
  // All that this one has, but for those: each is `name=value` with a 0 behind it, and one more ends them.
  std::wstring block;
  wchar_t* const mine = ::GetEnvironmentStringsW();
  for (const wchar_t* each = mine; each && *each; each += std::wcslen(each) + 1) {
    const std::wstring one = each;
    if (std::ranges::none_of(with, [&](const auto& w) { const std::wstring name = zen::detail::path_of(w.first).wstring() + L"="; return ::_wcsnicmp(one.c_str(), name.c_str(), name.size()) == 0; })) block += one + L'\0';
  }
  if (mine) ::FreeEnvironmentStringsW(mine);
  for (const auto& [name, value] : with) block += zen::detail::path_of(name + "=" + value).wstring() + L'\0';
  block += L'\0';
  std::wstring line = L"\"" + program.wstring() + L"\"";
  STARTUPINFOW how{sizeof how};
  PROCESS_INFORMATION made{};
  if (!::CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW, block.data(), program.parent_path().c_str(), &how, &made)) return *why = std::format("Windows' error {}", ::GetLastError()), 0;
  ::AllowSetForegroundWindow(made.dwProcessId); // whoever typed the word wants to see it
  ::CloseHandle(made.hThread), ::CloseHandle(made.hProcess);
  return made.dwProcessId;
}
bool still_runs(unsigned long program) {
  const HANDLE p = program ? ::OpenProcess(SYNCHRONIZE, FALSE, program) : nullptr;
  const bool runs = p && ::WaitForSingleObject(p, 0) == WAIT_TIMEOUT;
  if (p) ::CloseHandle(p);
  return runs;
}

} // namespace terminal
