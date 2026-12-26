#include "layers.hpp"
#include "window.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <dwmapi.h>

#include <algorithm>
#include <iterator>
#include <map>
#include <ranges>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace terminal {

namespace {
constexpr UINT stays = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;

DWORD process_of(HWND w) {
  DWORD process = 0;
  ::GetWindowThreadProcessId(w, &process);
  return process;
}
std::wstring program_of(DWORD process) {
  const HANDLE p = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process);
  wchar_t file[4096] = {};
  DWORD n = 4096;
  if (p && !::QueryFullProcessImageNameW(p, 0, file, &n)) n = 0;
  if (p) ::CloseHandle(p);
  return std::wstring(file, p ? n : 0);
}
/// It lies over all others in any case, as the session's dialog does, or goes with the window that it belongs to.
bool by_itself(HWND w) { return !(::GetWindowLongPtrW(w, GWL_EXSTYLE) & (WS_EX_TOPMOST | WS_EX_TOOLWINDOW)) && !::GetWindow(w, GW_OWNER); }
bool to_be_seen(HWND w) {
  DWORD cloaked = 0; // on another of Windows' desktops, or an app that is asleep
  return ::IsWindowVisible(w) && !::IsIconic(w) && (FAILED(::DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) || !cloaked);
}
bool lies_over(HWND a, HWND b) {
  for (HWND w = ::GetWindow(b, GW_HWNDPREV); w; w = ::GetWindow(w, GW_HWNDPREV))
    if (w == a) return true;
  return false;
}
/// The next above it that can be seen, of those that do not lie over all others.
HWND next_above(HWND w) {
  while ((w = ::GetWindow(w, GW_HWNDPREV)))
    if (to_be_seen(w) && by_itself(w)) return w;
  return nullptr;
}
/// Right below `after`, or with HWND_TOP over all. Windows does not always let a program put another's window up there; as
/// one of those that lie over all, and then no longer, it lets everybody.
bool put(HWND w, HWND after, UINT more = 0) {
  const auto there = [&] { return after == HWND_TOP ? !next_above(w) : lies_over(after, w); };
  if (::SetWindowPos(w, after, 0, 0, 0, 0, stays | more) && there()) return true;
  if (after == HWND_TOP) ::SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, stays | more), ::SetWindowPos(w, HWND_NOTOPMOST, 0, 0, 0, 0, stays | more);
  return there();
}
/// The session is at work for longer now and then, and nothing here waits for that.
bool answers(HWND w) {
  DWORD_PTR none = 0;
  return process_of(w) == ::GetCurrentProcessId() || ::SendMessageTimeoutW(w, WM_NULL, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 60, &none);
}
} // namespace

struct Layers::Impl {
  static inline Impl* the = nullptr; ///< the window's procedure and Windows' news are given no other way to it
  bool tried = false;
  mutable std::map<DWORD, bool> same; ///< whether a process runs this very program, until its number may be another's
  std::function<void()> news;
  HWND desk = nullptr, heard = nullptr;
  WNDPROC before = nullptr;
  DWORD session = 0;
  HWINEVENTHOOK hook = nullptr, minimised = nullptr, fronts = nullptr;
  int lifts = 0;               ///< it is this that moves the desk now, and nobody else may
  std::vector<HWND> with_it;   ///< put away together with the desk, the one on top first
  std::set<HWND> shown;        ///< and there again: that they are is said a little later, and is no news
  HWND given = nullptr;        ///< for a check: who has the keys
  HWND before_click = nullptr; ///< who had them until the click that is worked at
  bool clicked = false;
  ULONGLONG click_began = 0, click_over = 0;
  ULONGLONG awaited = 0;
  zen::Color ground, text;
  bool coloured = false;
  int came_and_went = 0;

  HWND front() const { return tried ? given : ::GetForegroundWindow(); }
  /// This program's, also of another that runs it (`--run`), and the session's.
  bool is_ours(HWND w) const {
    const DWORD p = process_of(w);
    if (p == ::GetCurrentProcessId() || (session && p == session)) return true;
    const auto known = same.find(p);
    return known == same.end() ? same[p] = program_of(p) == program_of(::GetCurrentProcessId()) : known->second;
  }
  /// All of WeaverOS's that can be seen, but for the desk, the one on top first.
  std::vector<HWND> ours() const {
    struct Look {
      const Impl& me;
      std::vector<HWND> all;
    } look{*this, {}};
    ::EnumWindows([](HWND w, LPARAM to) -> BOOL {
      Look& l = *reinterpret_cast<Look*>(to);
      if (w != l.me.desk && ::IsWindowVisible(w) && !::IsIconic(w) && l.me.is_ours(w) && by_itself(w)) l.all.push_back(w);
      return TRUE;
    }, reinterpret_cast<LPARAM>(&look));
    return look.all;
  }
  /// Nothing of the desk would be left to be seen: a game over the whole screen.
  bool covers(HWND w) const {
    RECT a{}, b{};
    ::GetWindowRect(w, &a), ::GetWindowRect(desk, &b);
    return a.left <= b.left && a.top <= b.top && a.right >= b.right && a.bottom >= b.bottom;
  }
  bool another_over_it() const {
    RECT d{}, r{}, both{};
    ::GetWindowRect(desk, &d);
    for (HWND w = desk; (w = next_above(w));)
      if (!is_ours(w) && ::GetWindowRect(w, &r) && ::IntersectRect(&both, &d, &r)) return true;
    return false;
  }

  void fetch() {
    same.clear(), before_click = nullptr;
    std::vector<HWND> all = ours(), below;
    std::vector<std::pair<HWND, HWND>> late; // which, and below which
    for (const HWND w : std::exchange(with_it, {}))
      if (::IsWindow(w) && !::IsWindowVisible(w)) all.push_back(w), shown.insert(w);
    ++lifts;
    std::map<DWORD, bool> hear; // asked once of each process: were it at once of one window and later of the next, their order would be lost
    const auto hears = [&](HWND w) {
      const auto [at, fresh] = hear.try_emplace(process_of(w), false);
      return fresh ? at->second = answers(w) : at->second;
    };
    // From the top down, each below the one before it and the desk last: it covers none of them on its way.
    HWND after = HWND_TOP, last = HWND_TOP;
    const auto lay = [&](HWND w) {
      if (!hears(w)) late.emplace_back(w, last), last = w;
      else if (put(w, after, SWP_SHOWWINDOW)) after = last = w;
    };
    for (const HWND w : all)
      if (covers(w)) below.push_back(w);
      else lay(w);
    if (!put(desk, after)) put(desk, HWND_TOP);
    after = last = desk;
    for (const HWND w : below) lay(w);
    for (const auto& [w, over] : late) { // done when its program gets to it, one after the other. Up by the way that nobody is denied, as nothing here sees what came of it
      const auto asks = [&](HWND to) { ::SetWindowPos(w, to, 0, 0, 0, 0, stays | SWP_SHOWWINDOW | SWP_ASYNCWINDOWPOS); };
      over == HWND_TOP ? (asks(HWND_TOPMOST), asks(HWND_NOTOPMOST)) : asks(over);
    }
    --lifts;
  }

  /// A window of the session's is there now. Windows puts that of a program that is not in front below the one that is.
  void came(HWND w) {
    if (shown.erase(w) || !desk || lifts || !::IsWindowVisible(desk) || !::IsWindowVisible(w) || !by_itself(w)) return;
    if (awaits() && front() == desk) awaited = 0, give(w);
    if (!lies_over(w, desk)) {
      ++lifts;
      const HWND above = next_above(desk);
      if (!put(w, above ? above : HWND_TOP) || !lies_over(w, desk)) ::SetWindowPos(desk, w, 0, 0, 0, 0, stays);
      --lifts;
    }
  }
  bool awaits() const { return awaited > ::GetTickCount64(); }
  /// Zengine makes all its windows by one class; the session's dialog has another, and colours of its own.
  void dress(HWND w) const {
    wchar_t its[80] = {};
    if (coloured && ::GetClassNameW(w, its, 80) && std::wstring(its) == L"SDL_app") dress_frame(reinterpret_cast<Window>(w), ground, text);
  }
  void dress_all() const {
    if (session) ::EnumWindows([](HWND w, LPARAM me) -> BOOL {
      const Impl& self = *reinterpret_cast<const Impl*>(me);
      if (process_of(w) == self.session) self.dress(w);
      return TRUE;
    }, reinterpret_cast<LPARAM>(this));
  }
  void give(HWND w) {
    const Quiet quiet;
    if (tried) given = w, (void)put(w, HWND_TOP);
    else ::SetForegroundWindow(w);
  }

  static void CALLBACK hear_of(HWINEVENTHOOK, DWORD what, HWND w, LONG object, LONG child, DWORD, DWORD) {
    if (!the || !w || object != OBJID_WINDOW || child != CHILDID_SELF || (what != EVENT_OBJECT_DESTROY && ::GetAncestor(w, GA_ROOT) != w)) return;
    if (what == EVENT_SYSTEM_FOREGROUND) return the->news ? the->news() : void(); // from one game to another nothing happens in this window
    if (what == EVENT_OBJECT_CREATE) return the->dress(w); // before it can be seen
    if (what == EVENT_OBJECT_SHOW) the->dress(w), the->came(w); // once more, as SDL has the system's dark or light by then
    ++the->came_and_went;
    if (the->news) the->news();
  }
  static LRESULT CALLBACK hear(HWND w, UINT m, WPARAM a, LPARAM b) {
    Impl* const self = the;
    if (!self || !self->before) return ::DefWindowProcW(w, m, a, b);
    const WNDPROC before = self->before;
    if (self->desk == w) switch (m) {
      case WM_MOUSEACTIVATE: self->before_click = self->front() == w ? nullptr : self->front(), self->clicked = true, self->click_began = ::GetTickCount64(), self->click_over = 0; break;
      case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        self->awaited = 0;
        if (!std::exchange(self->clicked, false)) self->before_click = nullptr;
        break;
      case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: self->click_over = ::GetTickCount64(); break;
      case WM_KEYDOWN: case WM_SYSKEYDOWN: self->before_click = nullptr, self->awaited = 0; break;
      case WM_WINDOWPOSCHANGING: // Windows brings to the front what is clicked; the desk stays where it lies
        if (!self->lifts) reinterpret_cast<WINDOWPOS*>(b)->flags |= SWP_NOZORDER;
        break;
      case WM_ACTIVATE: // by Alt+Tab or the taskbar: whoever picks it there wants to see it
        if (LOWORD(a) == WA_ACTIVE && ::GetTickCount64() - self->click_began > 500 && !Quiet::now && !self->lifts && ::IsWindowVisible(w) && self->another_over_it()) self->fetch();
        break;
      default: break;
    }
    if (m == WM_NCDESTROY) self->desk = self->heard = nullptr, self->before = nullptr, ::SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(before));
    return ::CallWindowProcW(before, w, m, a, b);
  }
};

Layers::Layers(bool tried, std::function<void()> news) : _(std::make_unique<Impl>()) { 
  _->tried = tried, _->news = std::move(news), Impl::the = _.get();
  _->fronts = ::SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, Impl::hear_of, 0, 0, WINEVENT_OUTOFCONTEXT);
}
Layers::~Layers() {
  for (const HWINEVENTHOOK h : {_->hook, _->minimised, _->fronts})
    if (h) ::UnhookWinEvent(h);
  // Nobody would bring them back: they are there again, and in nobody's way.
  for (const HWND w : _->with_it)
    if (process_of(w) != ::GetCurrentProcessId()) ::SetWindowPos(w, HWND_BOTTOM, 0, 0, 0, 0, stays | SWP_SHOWWINDOW | SWP_ASYNCWINDOWPOS);
  if (_->heard) ::SetWindowLongPtrW(_->heard, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(_->before));
  Impl::the = nullptr;
}

void Layers::desk(void* window) {
  const HWND w = static_cast<HWND>(window);
  _->desk = w;
  if (w && _->heard != w) _->heard = w, _->before = reinterpret_cast<WNDPROC>(::SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(Impl::hear)));
}
bool Layers::is_desk() const { return _->desk != nullptr; }

void Layers::session(unsigned long process) {
  if (std::exchange(_->session, process) == process) return;
  for (HWINEVENTHOOK* const h : {&_->hook, &_->minimised})
    if (*h) ::UnhookWinEvent(std::exchange(*h, nullptr));
  if (process) {
    _->hook = ::SetWinEventHook(EVENT_OBJECT_CREATE, EVENT_OBJECT_HIDE, nullptr, Impl::hear_of, process, 0, WINEVENT_OUTOFCONTEXT);
    _->minimised = ::SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND, nullptr, Impl::hear_of, process, 0, WINEVENT_OUTOFCONTEXT);
  }
  _->dress_all(), ++_->came_and_went;
}

void Layers::fetch() { _->fetch(); }
void Layers::put_away() {
  const Quiet quiet;
  const std::vector<HWND> before = std::exchange(_->with_it, _->ours());
  for (const HWND w : _->with_it | std::views::reverse) process_of(w) == ::GetCurrentProcessId() ? ::ShowWindow(w, SW_HIDE) : ::ShowWindowAsync(w, SW_HIDE);
  if (_->desk) ::ShowWindow(_->desk, SW_HIDE); // Zengine does so in its next step, and the desk would stand there alone until then
  std::ranges::copy_if(before, std::back_inserter(_->with_it), [&](HWND w) { return ::IsWindow(w) && std::ranges::find(_->with_it, w) == _->with_it.end(); }); // away already, and to come back all the same
}
bool Layers::in_front() {
  const HWND w = _->front();
  return w && (w == _->desk || (_->is_ours(w) && !(_->covers(w) && lies_over(w, _->desk))));
}
bool Layers::belongs(std::uintptr_t window) const {
  const HWND w = reinterpret_cast<HWND>(window);
  if (!w || process_of(w) == ::GetCurrentProcessId()) return w != nullptr;
  return _->desk && _->is_ours(w) && !_->covers(w);
}
void Layers::awaits() {
  _->awaited = ::GetTickCount64() + 20000;
  if (_->session) ::AllowSetForegroundWindow(_->session);
}
bool Layers::awaiting() const { return _->awaits(); }
void Layers::colours(const zen::Color& ground, const zen::Color& text) {
  _->ground = ground, _->text = text, _->coloured = true;
  _->dress_all();
}
int Layers::news() const { return _->came_and_went; }
bool Layers::is_down(Window w) const {
  const HWND it = reinterpret_cast<HWND>(w);
  return ::IsIconic(it) || (!::IsWindowVisible(it) && std::ranges::find(_->with_it, it) == _->with_it.end());
}
Layers::Window Layers::with_keys() {
  const HWND w = _->front();
  const bool clicking = !_->click_over || ::GetTickCount64() - _->click_over < 400; // whoever is told of it does so a step later
  return reinterpret_cast<Window>(w == _->desk && clicking && _->before_click && ::IsWindowVisible(_->before_click) ? _->before_click : w);
}
void Layers::forward(Window w) {
  const HWND it = reinterpret_cast<HWND>(w);
  if (!::IsWindow(it)) return;
  if (::IsIconic(it)) ::ShowWindowAsync(it, SW_RESTORE);
  _->give(it);
  if (_->desk && !lies_over(it, _->desk)) _->came(it);
}
void Layers::front_is(Window w) { _->given = reinterpret_cast<HWND>(w); }

} // namespace terminal
