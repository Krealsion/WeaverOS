#include "window.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <format>
#include <deque>
#include <sstream>
#include <utility>

#include <SDL3/SDL.h>

namespace terminal {

namespace {
constexpr UINT show_yourself = WM_APP + 1;
constexpr int the_hotkey = 1;

/// One name for each data folder, so that a terminal tried out in another is another terminal.
std::wstring class_of(const std::filesystem::path& data) {
  std::wstring where = std::filesystem::weakly_canonical(data).wstring();
  std::ranges::transform(where, where.begin(), [](wchar_t c) { return std::towlower(c); });
  return std::format(L"WeaverOS terminal {:016x}", std::hash<std::wstring>{}(where));
}
HWND other_of(const std::filesystem::path& data) { return ::FindWindowExW(HWND_MESSAGE, nullptr, class_of(data).c_str(), nullptr); }
} // namespace

bool show_the_other(const std::filesystem::path& data) {
  const HWND other = other_of(data);
  if (!other) return false;
  DWORD process = 0;
  ::GetWindowThreadProcessId(other, &process);
  ::AllowSetForegroundWindow(process); // the person started this one, so it may hand the front on
  return ::PostMessageW(other, show_yourself, 0, 0) != FALSE;
}

struct Panel::Impl {
  std::wstring name, title;
  HWND ear = nullptr, window = nullptr;
  bool tried = false;
  std::deque<std::string> typed; ///< by a check; SDL holds on to the letters until they are read
  bool away = false, enter_was_down = false;
  ULONGLONG came_up = 0;
  int times = 0;

  static LRESULT CALLBACK hear(HWND w, UINT m, WPARAM a, LPARAM b) {
    auto* self = reinterpret_cast<Impl*>(::GetWindowLongPtrW(w, GWLP_USERDATA));
    if (self && m == WM_HOTKEY) return self->toggle(), 0;
    if (self && m == show_yourself) return self->show(), 0;
    if (self && self->tried && m == WM_COPYDATA) return self->take(*reinterpret_cast<const COPYDATASTRUCT*>(b)), TRUE;
    return ::DefWindowProcW(w, m, a, b);
  }

  /// What a check types: words, or "<scancode> <down> <again> <modifiers>".
  void take(const COPYDATASTRUCT& d) {
    const std::string said(static_cast<const char*>(d.lpData), d.cbData);
    SDL_Event e{};
    if (d.dwData == 1) {
      typed.push_back(said);
      if (typed.size() > 1000) typed.pop_front();
      e.type = SDL_EVENT_TEXT_INPUT, e.text.text = typed.back().c_str();
    } else {
      int code = 0, down = 0, again = 0, with = 0;
      std::istringstream(said) >> code >> down >> again >> with;
      e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
      e.key.scancode = SDL_Scancode(code), e.key.down = down != 0, e.key.repeat = again != 0, e.key.mod = SDL_Keymod(with);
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
  bool in_front() { return the_window() && ::IsWindowVisible(window) && ::GetForegroundWindow() == window; }
  void toggle() { in_front() ? void(away = true) : void(show()); }
  bool show() {
    if (!the_window()) return false;
    POINT mouse{};
    ::GetCursorPos(&mouse);
    MONITORINFO screen{sizeof screen};
    ::GetMonitorInfoW(::MonitorFromPoint(mouse, MONITOR_DEFAULTTOPRIMARY), &screen);
    const RECT& r = screen.rcMonitor;
    const int tall = (r.bottom - r.top) * 2 / 5;
    ::SetWindowPos(window, HWND_TOPMOST, r.left, r.top, r.right - r.left, tall, SWP_SHOWWINDOW);
    ::SetForegroundWindow(window);
    away = false, came_up = ::GetTickCount64(), ++times;
    enter_was_down = ::GetAsyncKeyState(VK_RETURN) < 0;
    return true;
  }
};

Panel::Panel(const std::filesystem::path& data, std::wstring title, bool tried) : _(std::make_unique<Impl>()) {
  _->name = class_of(data), _->title = std::move(title), _->tried = tried;
  WNDCLASSW c{};
  c.lpfnWndProc = Impl::hear, c.hInstance = ::GetModuleHandleW(nullptr), c.lpszClassName = _->name.c_str();
  ::RegisterClassW(&c);
  _->ear = ::CreateWindowExW(0, _->name.c_str(), L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
  if (_->ear) ::SetWindowLongPtrW(_->ear, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(_.get()));
}
Panel::~Panel() {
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
bool Panel::show() { return _->show(); }
bool Panel::to_hide() { return std::exchange(_->away, false); }
int Panel::times_up() const { return _->times; }
bool Panel::enter_counts() {
  if (::GetTickCount64() - _->came_up < 300) return false;
  if (_->enter_was_down) _->enter_was_down = ::GetAsyncKeyState(VK_RETURN) < 0;
  return !_->enter_was_down;
}

} // namespace terminal
