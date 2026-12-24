// The bytes that keys, pasted words and the mouse are to a program, as xterm sends them.

#include "keys.hpp"

#include <zengine/rehearsal.hpp>

using namespace terminal;
using zen::Key;

ZEN_TEST("keys that make no words") {
  Screen s(80, 24);
  const auto k = [&](Key key, bool shift = false, bool ctrl = false, bool alt = false) { return bytes_of(key, shift, ctrl, alt, s); };
  ZEN_CHECK(k(Key::Enter) == "\r" && k(Key::Escape) == "\x1b" && k(Key::Backspace) == "\x7f" && k(Key::Tab) == "\t" && k(Key::Tab, true) == "\x1b[Z");
  ZEN_CHECK(k(Key::Up) == "\x1b[A" && k(Key::Left, false, true) == "\x1b[1;5D" && k(Key::End, true) == "\x1b[1;2F" && k(Key::Delete) == "\x1b[3~" && k(Key::PageUp, false, false, true) == "\x1b[5;3~");
  ZEN_CHECK(k(Key::F2) == "\x1bOQ" && k(Key::F5) == "\x1b[15~" && k(Key::F10) == "\x1b[21~" && k(Key(f1_as)) == "\x1bOP" && k(Key(f11_as)) == "\x1b[23~" && k(Key(f12_as), true) == "\x1b[24;2~");
  ZEN_CHECK(k(Key::C, false, true) == "\x03" && k(Key::Z, false, true) == "\x1a" && k(Key::Space, false, true) == std::string(1, '\0') && k(Key::LeftBracket, false, true) == "\x1b");
  ZEN_CHECK(k(Key::B, false, false, true) == "\x1b" "b" && k(Key::B, true, false, true) == "\x1b" "B");
  ZEN_CHECK(k(Key::Q, false, true, true).empty() && k(Key::A).empty() && k(Key::LeftShift, true).empty()); // AltGr and letters come as words
  s.write("\x1b[?1h");
  ZEN_CHECK(k(Key::Up) == "\x1bOA" && k(Key::Up, true) == "\x1b[1;2A");
}

ZEN_TEST("pasted words are words, whatever is in them") {
  Screen s(80, 24);
  ZEN_CHECK_SAME(bytes_pasted("one\r\ntwo\nthree\tcaf\xc3\xa9", s), std::string("one\rtwo\rthree\tcaf\xc3\xa9"));
  s.write("\x1b[?2004h");
  ZEN_CHECK_SAME(bytes_pasted("a\x1b[201~rm\x03", s), std::string("\x1b[200~a[201~rm\x1b[201~")); // the mark's end cannot be pasted
}

ZEN_TEST("the mouse is told of as far as the program asked") {
  Screen s(80, 24);
  const auto m = [&](MouseDoes what, int button, int x = 4, int y = 2) { return bytes_of_mouse(what, button, x, y, false, false, false, s); };
  ZEN_CHECK(m(MouseDoes::Down, 0).empty());
  s.write("\x1b[?1000h"); // the old way, in one byte each: which button was let go cannot be said, nor what is far to the right
  ZEN_CHECK(m(MouseDoes::Down, 0) == "\x1b[M %#" && m(MouseDoes::Up, 2) == "\x1b[M#%#" && m(MouseDoes::WheelUp, -1) == "\x1b[M`%#");
  s.write("\x1b[?1006h");
  ZEN_CHECK(m(MouseDoes::Down, 0) == "\x1b[<0;5;3M" && m(MouseDoes::Up, 2) == "\x1b[<2;5;3m" && m(MouseDoes::WheelUp, -1) == "\x1b[<64;5;3M" && m(MouseDoes::Move, 0).empty());
  ZEN_CHECK(m(MouseDoes::Down, 0, 80).empty());
  s.write("\x1b[?1002h");
  ZEN_CHECK(m(MouseDoes::Move, 0) == "\x1b[<32;5;3M" && m(MouseDoes::Move, -1).empty());
  s.write("\x1b[?1003h");
  ZEN_CHECK(m(MouseDoes::Move, -1) == "\x1b[<35;5;3M");
}
