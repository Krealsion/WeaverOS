// check-hand: a hand on a window of another application of this session. While a person moves a window or makes it another size,
// Windows takes this thread's messages in a loop of its own, and says to the window when that begins and ends. Here that loop is made
// by hand, with the same messages, and the window is moved from within it. Windows' own is never begun: it puts the person's pointer
// onto the window, also from a desktop that nobody sees, as there is one pointer for all of them. For kit/checks/below.py.

#include <zengine.hpp>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI // which has a Rectangle of its own
#include <windows.h>

using namespace zen;

namespace {
/// What it is told to do, by messages to a window of its own that is nowhere.
enum : UINT { takes = WM_APP + 1, steps, lets_go, holds, sweeps };
HWND the_window = nullptr;
bool holding = false;

void loop() {
  holding = true;
  ::SendMessageW(the_window, WM_ENTERSIZEMOVE, 0, 0);
  for (MSG m; holding && ::IsWindow(the_window);) {
    if (!::PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
      ::MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
      continue;
    }
    if (m.hwnd == the_window && m.message == WM_CANCELMODE) holding = false; // it is told to let go, as Windows' own is
    ::DispatchMessageW(&m);
  }
  holding = false;
  if (::IsWindow(the_window)) ::SendMessageW(the_window, WM_EXITSIZEMOVE, 0, 0);
}
/// So much to the right, and so much wider.
bool step(int right, int wider) {
  RECT r{};
  return holding && ::GetWindowRect(the_window, &r) &&
         ::SetWindowPos(the_window, nullptr, r.left + right, r.top, r.right - r.left + wider, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
}
LRESULT CALLBACK hear(HWND w, UINT m, WPARAM a, LPARAM b) {
  switch (m) {
  case takes: the_window = reinterpret_cast<HWND>(a); return loop(), 0;
  case steps: return step(int(a), int(b));
  case sweeps: // so many times so much wider, as a fast hand does it: with no time for any other message, and for no timer
    for (int i = 0; i < int(a); ++i) (void)step(0, int(b));
    return 1;
  case lets_go: holding = false; return 0;
  case holds: return holding ? 1 : 0;
  default: return ::DefWindowProcW(w, m, a, b);
  }
}
} // namespace

class Hand : public GameState {
public:
  static Window window() { return {.title = "check-hand", .width = 200, .height = 60}; }

  Hand() { root.add<Text>("Ear: {}", &_number).pin(Spot::Middle); }
  void start() override {
    WNDCLASSW c{};
    c.lpfnWndProc = ::hear, c.hInstance = ::GetModuleHandleW(nullptr), c.lpszClassName = L"check-hand";
    ::RegisterClassW(&c);
    _ear = ::CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
    _number = std::int64_t(reinterpret_cast<std::intptr_t>(_ear));
  }
  ~Hand() override {
    if (_ear) ::DestroyWindow(_ear), ::UnregisterClassW(L"check-hand", ::GetModuleHandleW(nullptr));
  }

private:
  HWND _ear = nullptr;
  std::int64_t _number = 0;
};

ZEN_GAME(Hand)
