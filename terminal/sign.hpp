#pragma once

// While the terminal is put away an alert has its sign in the taskbar, and nothing else is anywhere.
//
// A window that is hidden has no sign there, and one that is minimized has. The terminal's own is not the one to minimize: over
// the whole screen it is the desk, which goes and comes with all windows that lie over it. So the sign is of a window of its own.
// It is minimized for as long as it is there and never opens: whoever clicks the sign, or picks it by Alt+Tab, gets the terminal,
// as by the hotkey. It takes no key from anybody, and moves no other window.

#include <functional>
#include <memory>
#include <string>

namespace terminal {

class Sign {
public:
  /// Made on the thread that hears of the program's windows, and all of it is said there. `picked`: somebody wants what it stands for.
  /// Whoever brings that takes the sign away then, by `goes`.
  explicit Sign(std::function<void()> picked);
  ~Sign();
  Sign(const Sign&) = delete;
  Sign& operator=(const Sign&) = delete;
  void stands(const std::string& words, bool anew); ///< lit, as Windows lights the sign of a program that wants to be seen; `anew`: after some flashes
  void goes();

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

} // namespace terminal
