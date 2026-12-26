#include "layers.hpp"
#include "window.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <dwmapi.h>
#include <shobjidl.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <ranges>
#include <string>
#include <thread>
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
/// Right below `after`, or with HWND_TOP over all. Windows does not always let a program put a window up there; as one of those
/// that lie over all, and then no longer, it lets everybody. For a window of this program alone: whoever does this with
/// another's stands still for as long as that one does.
bool put(HWND w, HWND after) {
  const auto there = [&] { return after == HWND_TOP ? !next_above(w) : lies_over(after, w); };
  if (::SetWindowPos(w, after, 0, 0, 0, 0, stays | SWP_SHOWWINDOW) && there()) return true;
  if (after == HWND_TOP) ::SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, stays | SWP_SHOWWINDOW), ::SetWindowPos(w, HWND_NOTOPMOST, 0, 0, 0, 0, stays | SWP_SHOWWINDOW);
  return there();
}
/// The same asked of another program's, which does it when it gets to it, one thing after the other. Nobody waits for that.
void ask(HWND w, HWND after) {
  const auto asks = [&](HWND to) { ::SetWindowPos(w, to, 0, 0, 0, 0, stays | SWP_SHOWWINDOW | SWP_ASYNCWINDOWPOS); };
  after == HWND_TOP ? (asks(HWND_TOPMOST), asks(HWND_NOTOPMOST)) : asks(after);
}
bool is_done(HWND w, HWND after) { return ::IsWindowVisible(w) && by_itself(w) && next_above(w) == (after == HWND_TOP ? nullptr : after); }
bool is_mine(HWND w) { return process_of(w) == ::GetCurrentProcessId(); }

/// Windows' taskbar lies over all windows, and steps back while one has the keys that fills its screen, or is marked as one that
/// does. It is another program's, which may be busy: it is told by a thread of its own, and nobody waits.
class Taskbar {
public:
  void step_back_for(HWND w, bool yes) {
    if (!_) std::thread(tell, _ = std::make_shared<Shared>()).detach();
    const std::lock_guard lock(_->m);
    _->to_say.emplace_back(w, yes), _->wakes.notify_all();
  }
  /// What was to be said is said, or a moment is over.
  ~Taskbar() {
    if (!_) return;
    std::unique_lock lock(_->m);
    (void)_->wakes.wait_for(lock, std::chrono::milliseconds(300), [&] { return _->to_say.empty(); });
    _->over = true, _->wakes.notify_all();
  }

private:
  struct Shared {
    std::mutex m;
    std::condition_variable wakes;
    std::deque<std::pair<HWND, bool>> to_say;
    bool over = false;
  };
  static void tell(std::shared_ptr<Shared> s) {
    (void)::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); // as the taskbar's object wants it
    ITaskbarList2* bar = nullptr;
    if (FAILED(::CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&bar))) || FAILED(bar->HrInit())) bar = nullptr;
    for (std::unique_lock lock(s->m); s->wakes.wait(lock, [&] { return s->over || !s->to_say.empty(); }), !s->over;) {
      const auto [w, yes] = s->to_say.front();
      lock.unlock();
      if (bar) (void)bar->MarkFullscreenWindow(w, yes);
      lock.lock();
      s->to_say.pop_front(), s->wakes.notify_all();
    }
  }
  std::shared_ptr<Shared> _;
};
} // namespace

struct Layers::Impl {
  static inline Impl* the = nullptr; ///< the window's procedure and Windows' news are given no other way to it
  bool tried = false;
  mutable std::map<DWORD, bool> same; ///< whether a process runs this very program, until its number may be another's
  std::function<void()> news;
  HWND desk = nullptr, heard = nullptr;
  WNDPROC before = nullptr;
  DWORD session = 0;
  HWINEVENTHOOK hook = nullptr, minimised = nullptr, fronts = nullptr, moves = nullptr;
  int lifts = 0;               ///< it is this that moves the desk now, and nobody else may
  std::vector<HWND> with_it;   ///< put away together with the desk, the one on top first
  std::map<HWND, ULONGLONG> shown; ///< and there again, since when: that they are is said a little later, and is no news
  HWND given = nullptr;        ///< for a check: who has the keys
  HWND before_click = nullptr; ///< who had them until the click that is worked at
  bool clicked = false;
  ULONGLONG click_began = 0, click_over = 0;
  ULONGLONG awaited = 0;
  zen::Color ground, text;
  bool coloured = false;
  int came_and_went = 0;
  std::set<HWND> fills; ///< the taskbar steps back for these
  Taskbar taskbar;
  /// Those on the desk's own screen, while there is a desk to be seen.
  void tend_taskbar() {
    std::set<HWND> now;
    if (desk && ::IsWindowVisible(desk))
      for (const HWND w : ours())
        if (::MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST) == ::MonitorFromWindow(desk, MONITOR_DEFAULTTONEAREST)) now.insert(w);
    const auto says = [&](const std::set<HWND>& which, const std::set<HWND>& not_these, bool yes) {
      for (const HWND w : which)
        if (!not_these.contains(w) && ::IsWindow(w) && !tried) taskbar.step_back_for(w, yes); // a check's windows are on a desktop that has none
    };
    says(now, fills, true), says(fills, now, false);
    fills = std::move(now);
  }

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
    std::vector<HWND> all, below;
    const ULONGLONG now = ::GetTickCount64();
    for (const HWND w : ours()) covers(w) ? below.push_back(w) : all.push_back(w);
    for (const HWND w : std::exchange(with_it, {})) {
      if (!::IsWindow(w)) continue;
      shown[w] = now;
      if (std::ranges::find(all, w) == all.end() && std::ranges::find(below, w) == below.end()) covers(w) ? below.push_back(w) : all.push_back(w);
    }
    ++lifts;
    // From the top down, each below the one before it and the desk last: it covers none of them on its way. The session is at
    // work for longer now and then, as it loads a game. It has a moment; then the desk comes without its windows, and they follow.
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(80);
    bool in_time = true;
    const auto lay = [&](const std::vector<HWND>& which, HWND after) {
      HWND first_after = after; // of those that were asked in one go
      for (std::size_t i = 0, asked = 0; i < which.size(); ++i) {
        const HWND w = which[i];
        if (is_mine(w)) {
          (void)put(w, after), after = first_after = w, asked = i + 1;
          continue;
        }
        ask(w, after), after = w;
        if (i + 1 < which.size() && !is_mine(which[i + 1])) continue;
        for (HWND above = first_after; asked <= i; above = which[asked++])
          while (in_time && !is_done(which[asked], above)) in_time = std::chrono::steady_clock::now() < until, ::Sleep(1);
        first_after = w;
      }
      return after;
    };
    const HWND last = lay(all, HWND_TOP);
    if (!in_time || !put(desk, last)) (void)put(desk, HWND_TOP);
    if (!in_time) (void)lay(all, HWND_TOP); // some of them were there already, and lie below it now
    (void)lay(below, desk);
    --lifts;
  }

  /// A window of the session's is there now. Windows puts that of a program that is not in front below the one that is.
  void came(HWND w) {
    if (const auto at = shown.extract(w); at && ::GetTickCount64() - at.mapped() < 10000) return;
    if (!desk || lifts || !::IsWindowVisible(desk) || !::IsWindowVisible(w) || !by_itself(w)) return;
    if (awaits() && front() == desk) return awaited = 0, give(w);
    if (!lies_over(w, desk)) {
      const HWND above = next_above(desk);
      ask(w, above ? above : HWND_TOP);
    }
  }
  /// The session is known from now on, and has windows already: nobody was told as they came, and as the desk was fetched they were
  /// taken for others'. So it is after `restart`, where the session is there before the new terminal is. They lie over it, as they lay.
  void came_before() {
    if (!desk || !::IsWindowVisible(desk)) return;
    HWND after = next_above(desk);
    for (const HWND w : ours())
      if (process_of(w) == session && !covers(w) && !lies_over(w, desk)) ask(w, after ? after : HWND_TOP), after = w;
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
    if (tried) given = w;
    if (tried || !::SetForegroundWindow(w)) ask(w, HWND_TOP); // Windows says no, and it is to be seen all the same
  }

  static void CALLBACK hear_of(HWINEVENTHOOK, DWORD what, HWND w, LONG object, LONG child, DWORD, DWORD) {
    if (!the || !w || object != OBJID_WINDOW || child != CHILDID_SELF || (what != EVENT_OBJECT_DESTROY && ::GetAncestor(w, GA_ROOT) != w)) return;
    if (what == EVENT_SYSTEM_FOREGROUND || what == EVENT_SYSTEM_MOVESIZEEND) return the->tend_taskbar(), the->news ? the->news() : void(); // from one game to another nothing happens in this window
    if (what == EVENT_OBJECT_CREATE) return the->dress(w); // before it can be seen
    if (what == EVENT_OBJECT_SHOW) the->dress(w), the->came(w), the->tend_taskbar(); // once more, as SDL has the system's dark or light by then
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
  _->moves = ::SetWinEventHook(EVENT_SYSTEM_MOVESIZEEND, EVENT_SYSTEM_MOVESIZEEND, nullptr, Impl::hear_of, 0, 0, WINEVENT_OUTOFCONTEXT);
}
Layers::~Layers() {
  for (const HWINEVENTHOOK h : {_->hook, _->minimised, _->fronts, _->moves})
    if (h) ::UnhookWinEvent(h);
  _->desk = nullptr, _->tend_taskbar();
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
  if (!w) _->tend_taskbar();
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
  if (process) _->came_before(), _->tend_taskbar();
}

void Layers::fetch() { _->fetch(), _->tend_taskbar(); }
void Layers::put_away() {
  const Quiet quiet;
  const std::vector<HWND> before = std::exchange(_->with_it, _->ours());
  for (const HWND w : _->with_it | std::views::reverse) process_of(w) == ::GetCurrentProcessId() ? ::ShowWindow(w, SW_HIDE) : ::ShowWindowAsync(w, SW_HIDE);
  if (_->desk) ::ShowWindow(_->desk, SW_HIDE); // Zengine does so in its next step, and the desk would stand there alone until then
  std::ranges::copy_if(before, std::back_inserter(_->with_it), [&](HWND w) { return ::IsWindow(w) && std::ranges::find(_->with_it, w) == _->with_it.end(); }); // away already, and to come back all the same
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
std::vector<Layers::Window> Layers::without_taskbar() const {
  std::vector<Window> out;
  for (const HWND w : _->fills) out.push_back(reinterpret_cast<Window>(w));
  return out;
}
std::vector<zen::Rectangle> Layers::covered() const {
  std::vector<zen::Rectangle> out;
  RECT d{}, r{}, both{};
  if (!_->desk || !::GetWindowRect(_->desk, &d)) return out;
  for (HWND w = _->desk; (w = next_above(w));)
    if (::GetWindowRect(w, &r) && ::IntersectRect(&both, &d, &r)) out.push_back({double(both.left - d.left), double(both.top - d.top), double(both.right - both.left), double(both.bottom - both.top)});
  return out;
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
}
void Layers::front_is(Window w) { _->given = reinterpret_cast<HWND>(w); }

namespace {
/// Its box as Windows has it, and as it is seen: a frame has some pixels around it that are only to be taken hold of.
bool boxes_of(HWND w, RECT* all, RECT* seen) {
  if (!::IsWindow(w) || !::GetWindowRect(w, all)) return false;
  if (FAILED(::DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, seen, sizeof *seen)) || seen->right <= seen->left) *seen = *all;
  return true;
}
} // namespace

zen::Rectangle Layers::box_of(Window w) const {
  RECT all{}, seen{};
  if (!boxes_of(reinterpret_cast<HWND>(w), &all, &seen) || ::IsIconic(reinterpret_cast<HWND>(w))) return {};
  return {double(seen.left), double(seen.top), double(seen.right - seen.left), double(seen.bottom - seen.top)};
}
void Layers::stand(Window w, const zen::Rectangle& at) {
  const HWND it = reinterpret_cast<HWND>(w);
  RECT all{}, seen{};
  if (!boxes_of(it, &all, &seen) || ::IsIconic(it)) return;
  if (::IsZoomed(it)) ::ShowWindowAsync(it, SW_RESTORE);
  const int l = seen.left - all.left, t = seen.top - all.top, r = all.right - seen.right, b = all.bottom - seen.bottom;
  ::SetWindowPos(it, nullptr, int(at.x) - l, int(at.y) - t, int(at.width) + l + r, int(at.height) + t + b, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_ASYNCWINDOWPOS);
}

} // namespace terminal
