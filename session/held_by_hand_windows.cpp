#include "held_by_hand.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <SDL3/SDL.h>

#include <map>
#include <utility>

namespace living {

struct HeldByHand::Ear {
  static constexpr UINT_PTR ours = 0x4c57;  ///< the timer's number; SDL has one of its own there
  static constexpr ULONGLONG between = 8;   ///< milliseconds from one turn to the next while a window is only moved: what is in it needs no other picture
  static inline HeldByHand* the = nullptr;  ///< the windows' procedure is given no other way to it
  static inline std::map<HWND, WNDPROC> before;
  static inline HWND held = nullptr;
  static inline ULONGLONG last = 0;
  static inline SIZE size{};

  static SIZE size_of(HWND w) {
    RECT r{};
    ::GetClientRect(w, &r);
    return {r.right, r.bottom};
  }
  static void hears(SDL_Window* window) {
    const HWND w = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (w && !before.contains(w) && ::GetWindowThreadProcessId(w, nullptr) == ::GetCurrentThreadId())
      before[w] = reinterpret_cast<WNDPROC>(::SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(hear)));
  }
  static LRESULT CALLBACK hear(HWND w, UINT m, WPARAM a, LPARAM b) {
    const auto at = before.find(w);
    if (at == before.end()) return ::DefWindowProcW(w, m, a, b);
    const WNDPROC next = at->second; // the window may be gone by the time that this comes back
    if (m == WM_TIMER && a == ours) {
      if (the && held == w) the->take_a_turn(w);
      else ::KillTimer(w, ours);
      return 0;
    }
    if (m == WM_NCDESTROY) {
      before.erase(at), held = held == w ? nullptr : held;
      ::SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(next));
    }
    const LRESULT r = ::CallWindowProcW(next, w, m, a, b);
    if (!the || !before.contains(w)) return r;
    if (m == WM_ENTERSIZEMOVE || m == WM_ENTERMENULOOP) {
      held = w, size = size_of(w);
      ::SetTimer(w, ours, USER_TIMER_MINIMUM, nullptr);
    } else if (m == WM_EXITSIZEMOVE || m == WM_EXITMENULOOP) {
      ::KillTimer(w, ours), held = nullptr;
    } else if (m == WM_WINDOWPOSCHANGED && held == w) {
      // While the mouse moves Windows has no time for timers. And in another size it is another picture, at once.
      const SIZE is = size_of(w), was = std::exchange(size, is);
      if (is.cx != was.cx || is.cy != was.cy || ::GetTickCount64() - last >= between) the->take_a_turn(w);
    }
    return r;
  }
};

HeldByHand::HeldByHand(std::function<bool()> turn) : _turn(std::move(turn)) {
  Ear::the = this, Ear::held = nullptr;
  SDL_Window** const all = SDL_GetWindows(nullptr);
  for (int i = 0; all && all[i]; ++i) Ear::hears(all[i]);
  SDL_free(all);
  SDL_AddEventWatch(comes_up, this);
}
HeldByHand::~HeldByHand() {
  SDL_RemoveEventWatch(comes_up, this);
  Ear::the = nullptr, Ear::held = nullptr;
  // A window that somebody else hears by now, on top of this, goes on through here until it is closed.
  std::erase_if(Ear::before, [](const auto& each) {
    ::KillTimer(each.first, Ear::ours);
    return ::GetWindowLongPtrW(each.first, GWLP_WNDPROC) == reinterpret_cast<LONG_PTR>(Ear::hear) && ::SetWindowLongPtrW(each.first, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(each.second));
  });
}

bool HeldByHand::comes_up(void*, SDL_Event* e) {
  if (e->type == SDL_EVENT_WINDOW_SHOWN)
    if (SDL_Window* const w = SDL_GetWindowFromID(e->window.windowID)) Ear::hears(w);
  return true;
}

void HeldByHand::take_a_turn(void* window) {
  if (_not_now || _wrong) return;
  bool goes_on = false;
  {
    const NotNow alone(*this);
    try {
      goes_on = _turn();
    } catch (...) {
      _wrong = std::current_exception();
    }
  }
  Ear::last = ::GetTickCount64();
  if (!goes_on) ::PostMessageW(static_cast<HWND>(window), WM_CANCELMODE, 0, 0); // Windows lets go of it, and its loop is over
}

void HeldByHand::let_go() {
  Ear::held = nullptr;
  if (_wrong) std::rethrow_exception(std::exchange(_wrong, nullptr));
}

} // namespace living
