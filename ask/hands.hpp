#pragma once

// Whose hands a press came from, as far as X11 tells. There any program that may open a window can press in any other;
// what it does so comes marked, by a device that is no device (the XTEST extension's) or as an event that was sent. Such
// a press is dropped before anybody sees it. It is a sign for whoever meant well, and no wall: a program that means harm
// can cover the window, or change the files beside it. On Wayland no program can, unless the person let it.

#include <SDL3/SDL.h>

#include <memory>
#include <string>

namespace ask {

class Hands {
public:
  /// Before the first window. On any other display it does nothing.
  Hands();
  ~Hands();
  Hands(const Hands&) = delete;
  Hands& operator=(const Hands&) = delete;
  /// How many presses of programs were dropped until now.
  int dropped() const;

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

} // namespace ask
