// While a hand has a window, Windows has a loop of its own, and the session's turns are taken in there. A window that is never
// shown is told here what it is told then.

#include "held_by_hand.hpp"

#include <zengine/rehearsal.hpp>

#include <SDL3/SDL.h>

#include <stdexcept>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

using namespace living;

namespace {

struct Unseen {
  SDL_Window* window = nullptr;
  HWND w = nullptr;
  Unseen() {
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
    window = SDL_CreateWindow("held", 300, 200, SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE);
    w = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
  }
  ~Unseen() { close(), SDL_QuitSubSystem(SDL_INIT_VIDEO); }
  void close() {
    if (window) SDL_DestroyWindow(window);
    window = nullptr;
  }
  void taken() { ::SendMessageW(w, WM_ENTERSIZEMOVE, 0, 0); }
  void let_go() { ::SendMessageW(w, WM_EXITSIZEMOVE, 0, 0); }
  void sized(int width) { ::SetWindowPos(w, nullptr, 0, 0, width, 300, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); }
  /// What Windows' loop does: it hands out what comes, for so long.
  void loops(DWORD ms) {
    const ULONGLONG until = ::GetTickCount64() + ms;
    for (MSG m; ::GetTickCount64() < until;)
      if (::PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) ::DispatchMessageW(&m);
      else ::Sleep(1);
  }
  bool to_cancel() {
    MSG m;
    return ::PeekMessageW(&m, w, WM_CANCELMODE, WM_CANCELMODE, PM_REMOVE) != 0;
  }
};

} // namespace

ZEN_TEST("a turn is taken at each other size while a hand has the window, and none before or after") {
  Unseen u;
  std::vector<int> wide;
  HeldByHand held([&] {
    int w = 0;
    SDL_GetWindowSize(u.window, &w, nullptr);
    return wide.push_back(w), true;
  });
  u.sized(400);
  ZEN_CHECK(wide.empty());
  u.taken();
  for (int to : {500, 600, 700}) u.sized(to);
  ZEN_CHECK_SAME(wide.size(), 3u);
  ZEN_CHECK(wide.size() == 3 && wide[1] - wide[0] == 100 && wide[2] - wide[1] == 100); // each in the size it has by then
  u.let_go();
  u.sized(800);
  ZEN_CHECK_SAME(wide.size(), 3u);
}

ZEN_TEST("turns are taken while the hand rests, and end as it lets go") {
  Unseen u;
  int turns = 0;
  HeldByHand held([&] { return ++turns, true; });
  u.loops(60);
  ZEN_CHECK_SAME(turns, 0);
  u.taken(), u.loops(400);
  const int then = turns;
  ZEN_CHECK(then >= 8); // some sixty a second; a busy PC has fewer
  u.let_go(), u.loops(60);
  ZEN_CHECK_SAME(turns, then);
}

ZEN_TEST("so they are while the menu of its title is open") {
  Unseen u;
  int turns = 0;
  HeldByHand held([&] { return ++turns, true; });
  ::SendMessageW(u.w, WM_ENTERMENULOOP, 0, 0), u.loops(200);
  const int then = turns;
  ZEN_CHECK(then >= 4);
  ::SendMessageW(u.w, WM_EXITMENULOOP, 0, 0), u.loops(60);
  ZEN_CHECK_SAME(turns, then);
}

ZEN_TEST("no turn is taken within another") {
  Unseen u;
  int turns = 0, wide = 500;
  HeldByHand held([&] { return ++turns, u.sized(wide += 10), true; });
  u.taken();
  u.sized(400);
  ZEN_CHECK_SAME(turns, 1);
  {
    const HeldByHand::NotNow under_way(held);
    u.sized(300);
    ZEN_CHECK_SAME(turns, 1);
  }
  u.sized(350);
  ZEN_CHECK_SAME(turns, 2);
  u.let_go();
}

ZEN_TEST("what goes wrong in a turn in there goes on from where the loop is over, and no further turn is taken before") {
  Unseen u;
  int turns = 0;
  HeldByHand held([&]() -> bool { ++turns; throw std::runtime_error("it went wrong"); });
  u.taken();
  u.sized(400), u.sized(500);
  ZEN_CHECK_SAME(turns, 1);
  ZEN_CHECK(u.to_cancel()); // Windows is asked to let go of it
  std::string said;
  try {
    held.let_go();
  } catch (const std::exception& e) {
    said = e.what();
  }
  ZEN_CHECK_SAME(said, "it went wrong");
  held.let_go(); // once
}

ZEN_TEST("a program that is to end while a hand has its window asks Windows to let go") {
  Unseen u;
  bool ends = false;
  HeldByHand held([&] { return !ends; });
  u.taken(), u.sized(400);
  ZEN_CHECK(!u.to_cancel());
  ends = true, u.sized(500);
  ZEN_CHECK(u.to_cancel());
  u.let_go();
}

ZEN_TEST("a window may be closed in a turn that is taken while a hand has it") {
  Unseen u, other;
  int turns = 0;
  HeldByHand held([&] { return ++turns, u.close(), true; });
  u.taken(), u.sized(400);
  ZEN_CHECK_SAME(turns, 1);
  other.taken(), other.sized(400), other.let_go(); // and the next one is heard
  ZEN_CHECK_SAME(turns, 2);
}

ZEN_TEST("a window that somebody else hears as well goes on, also when nobody takes turns any more") {
  Unseen u;
  static WNDPROC before = nullptr;
  static int heard = 0;
  heard = 0;
  {
    HeldByHand held([] { return true; });
    before = reinterpret_cast<WNDPROC>(::SetWindowLongPtrW(u.w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(+[](HWND w, UINT m, WPARAM a, LPARAM b) -> LRESULT {
      return ++heard, ::CallWindowProcW(before, w, m, a, b);
    })));
  }
  u.sized(420);
  int wide = 0;
  SDL_GetWindowSize(u.window, &wide, nullptr);
  ZEN_CHECK(heard > 0 && wide > 380 && wide <= 420); // SDL has heard of it through all of them
}
