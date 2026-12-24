#pragma once

// Whose hands a press came from, as far as X11 tells. There any program that may open a window can press in any other;
// what it does so comes marked, by a device that is no device (the XTEST extension's) or as an event that was sent. Such
// a press is dropped before anybody sees it, or it is known for what it is. That is a sign for whoever meant well, and no
// wall: a program that means harm can press in the name of the keyboard that is there, which X11 lets it, cover the
// window, or change the files beside it. On Wayland no program can press here, unless the person let it.
//
// Somebody at another machine, or with keys on the screen, has no hands but such, and nobody can tell them from a program.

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
  /// Programs' presses are taken from now on, or dropped.
  void take(bool yes);
  /// How many presses of programs were dropped until now.
  int dropped() const;
  /// To be asked once for each key or button that went down, as SDL's queue gives them: whether a program did it.
  bool a_program();

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

} // namespace ask
