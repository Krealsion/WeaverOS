#pragma once

// While the terminal is put away an alert has its sign in the taskbar, and nothing else is anywhere.
//
// A window that is hidden has no sign there, and one that is minimized has. The terminal's own is not the one to minimize: over
// the whole screen it is the desk, which goes and comes with all windows that lie over it. So the sign is of a window of its own.
// It is minimized for as long as it is there and never opens: whoever clicks the sign, or picks it by Alt+Tab, gets the terminal,
// as by the hotkey. It takes no key from anybody, and moves no other window.
//
// It lives on a thread of its own. Windows makes a window minimized, or minimizes it, for one program after the other, and whoever
// asks for it stands still until it is done: a second on a quiet PC, and up to 42 were seen on a busy one. On the terminal's own
// thread neither the hotkey nor a key nor a letter would be heard for so long. Here only the sign comes later.

#include <functional>
#include <memory>
#include <string>

namespace terminal {

class Sign {
public:
  /// It is made ready at once, and nothing of it is seen. `picked`: somebody wants what it stands for. That is said on the sign's
  /// thread. Whoever brings that takes the sign away then, by `goes`.
  /// `before`: asked on that thread before the window is made, by a check. It takes as long there as Windows may, or says that there
  /// is to be none.
  explicit Sign(std::function<void()> picked, std::function<bool()> before = {});
  ~Sign();
  Sign(const Sign&) = delete;
  Sign& operator=(const Sign&) = delete;
  void stands(const std::string& words, bool anew); ///< lit, as Windows lights the sign of a program that wants to be seen; `anew`: after some flashes
  void goes();

private:
  struct Impl;
  std::shared_ptr<Impl> _;
};

} // namespace terminal
