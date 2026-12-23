#pragma once

// Keys and the mouse as a text program hears them: the bytes xterm sends.

#include "cells.hpp"

#include <zengine/input.hpp>

#include <string>

namespace terminal {

/// F1, F11 and F12 are Zengine's player's own; the window hands them on as these, that no keyboard has
/// (window.cpp).
inline constexpr std::int64_t f1_as = 104, f11_as = 114, f12_as = 115;

/// What a key that makes no words sends. Empty for one that says nothing, or whose words come as words.
std::string bytes_of(zen::Key key, bool shift, bool ctrl, bool alt, const Screen& screen);
/// Words that are pasted: marked as such when the program asks for that, their lines ended as Enter does it,
/// and with nothing in them that could end the marking early or be a key.
std::string bytes_pasted(const std::string& words, const Screen& screen);

enum class MouseDoes { Down, Up, Move, WheelUp, WheelDown };
/// `button`: 0 left, 1 middle, 2 right; -1 for none. Empty when the program did not ask for this.
std::string bytes_of_mouse(MouseDoes what, int button, int x, int y, bool shift, bool ctrl, bool alt, const Screen& screen);

} // namespace terminal
