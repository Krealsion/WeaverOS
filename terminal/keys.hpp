#pragma once

// Keys and the mouse as a text program hears them: the bytes xterm sends.

#include "cells.hpp"

#include <zengine/input.hpp>

#include <string>
#include <vector>

namespace terminal {

/// F1, F11 and F12 are Zengine's player's own; the window hands them on as these, that no keyboard has
/// (window.cpp).
inline constexpr std::int64_t f1_as = 104, f11_as = 114, f12_as = 115;

/// Each system's own ways in a tab. On Linux Ctrl+V is a key like any other, which vim and a shell have a use for, so it is
/// Ctrl+Shift+V that pastes; and words that are chosen can be put in with the middle button, there and in other windows.
inline constexpr bool as_on_linux =
#if defined(__linux__)
    true;
#else
    false;
#endif

/// One key as it went down, or words that came, with what was held just then.
struct Stroke {
  zen::Key key = zen::Key::None; ///< None: words
  bool again = false;            ///< it is held, and repeats
  bool shift = false, ctrl = false, alt = false;
  std::string typed, pasted;
};
/// What came of the keyboard in this step, in its order. How things stand at a step's end does not tell that: in one that
/// took long, a line, Enter and the next line would run into each other, and a letter would have the Ctrl of the one before.
std::vector<Stroke> strokes_of(const zen::Input& input);
/// It is only a key so far, and what it writes comes right behind it as a stroke of its own.
bool will_write(const Stroke& s);

/// What a key that makes no words sends. Empty for one that says nothing, or whose words come as words.
std::string bytes_of(zen::Key key, bool shift, bool ctrl, bool alt, const Screen& screen);
/// Words that are pasted: marked as such when the program asks for that, their lines ended as Enter does it,
/// and with nothing in them that could end the marking early or be a key.
std::string bytes_pasted(const std::string& words, const Screen& screen);

enum class MouseDoes { Down, Up, Move, WheelUp, WheelDown };
/// `button`: 0 left, 1 middle, 2 right; -1 for none. Empty when the program did not ask for this.
std::string bytes_of_mouse(MouseDoes what, int button, int x, int y, bool shift, bool ctrl, bool alt, const Screen& screen);

} // namespace terminal
