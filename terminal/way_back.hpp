#pragma once

// A strip at the foot of the screen that says how the terminal is had back, while all of it is put away in the house tour. Nothing
// else is anywhere then, and somebody who has pressed that key for the first time may not know it a moment later.
//
// It lies over all windows, takes no key from anybody, and a click on it is the hotkey. It is no window of the desk's: what is put
// away and fetched together (layers.hpp) goes by without it.

#include <zengine/types.hpp>

#include <functional>
#include <memory>
#include <string>

namespace terminal {

class WayBack {
public:
  /// Made on the thread that hears of the program's windows, and all of it is said there. `picked`: it was clicked.
  explicit WayBack(std::function<void()> picked);
  ~WayBack();
  WayBack(const WayBack&) = delete;
  WayBack& operator=(const WayBack&) = delete;
  /// At the foot of the screen that has this point on it.
  void stands(const std::string& words, zen::Vector2 on, const zen::Color& ground, const zen::Color& text, const zen::Color& rim);
  void goes();

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

} // namespace terminal
