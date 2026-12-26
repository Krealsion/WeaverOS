#include "keys.hpp"

#include <algorithm>
#include <format>

namespace terminal {

using zen::Key;

std::vector<Stroke> strokes_of(const zen::Input& input) {
  using Kind = zen::Event::Kind;
  // What was held as the step began: what is held now, but for those that went down or up since.
  struct With {
    Key left, right;
    bool held[2];
    bool now() const { return held[0] || held[1]; }
  } with[] = {{Key::LeftShift, Key::RightShift, {}}, {Key::LeftCtrl, Key::RightCtrl, {}}, {Key::LeftAlt, Key::RightAlt, {}}};
  for (With& w : with)
    for (int side = 0; side < 2; ++side) {
      const Key key = side ? w.right : w.left;
      w.held[side] = input.held(key);
      for (const zen::Event& e : input.happened())
        if ((e.kind == Kind::KeyDown || e.kind == Kind::KeyUp) && Key(e.which) == key) {
          w.held[side] = e.kind == Kind::KeyUp;
          break;
        }
    }
  std::vector<Stroke> out;
  for (const zen::Event& e : input.happened()) {
    const Key key = Key(e.which);
    if (e.kind == Kind::Unfocused)
      for (With& w : with) w.held[0] = w.held[1] = false;
    if (e.kind == Kind::KeyDown || e.kind == Kind::KeyUp)
      for (With& w : with) {
        if (key == w.left) w.held[0] = e.kind == Kind::KeyDown;
        if (key == w.right) w.held[1] = e.kind == Kind::KeyDown;
      }
    Stroke s{.again = e.kind == Kind::KeyAgain, .shift = with[0].now(), .ctrl = with[1].now(), .alt = with[2].now()};
    if (e.kind == Kind::KeyDown || (e.kind == Kind::KeyAgain && input.repeated(key))) s.key = key;
    else if (e.kind == Kind::Typed) s.typed = e.text;
    else if (e.kind == Kind::Pasted) s.pasted = e.text;
    else continue;
    out.push_back(std::move(s));
  }
  return out;
}

bool will_write(const Stroke& s) {
  if (!s.typed.empty() || !s.pasted.empty() || s.ctrl != s.alt) return false; // Ctrl and Alt together write on some keyboards
  const int k = int(s.key);
  return (k >= int(Key::A) && k <= int(Key::Num0)) || (k >= int(Key::Space) && k <= int(Key::Space) + 12) || (k >= int(Key::PadDivide) && k <= int(Key::PadPlus)) || (k > int(Key::PadEnter) && k <= int(Key::PadEnter) + 12);
}

std::string bytes_of(Key key, bool shift, bool ctrl, bool alt, const Screen& screen) {
  const auto k = std::int64_t(key);
  const int with = 1 + shift + 2 * alt + 4 * ctrl;
  const std::string first = alt ? "\x1b" : "";
  // Those with a letter at their end, and those with a number and ~.
  const auto lettered = [&](char c) {
    if (with > 1) return std::format("\x1b[1;{}{}", with, c);
    return std::string(screen.arrows_as_application() || (c >= 'P' && c <= 'S') ? "\x1bO" : "\x1b[") + c;
  };
  const auto numbered = [&](int n) { return with > 1 ? std::format("\x1b[{};{}~", n, with) : std::format("\x1b[{}~", n); };
  switch (key) {
  case Key::Enter: case Key::PadEnter: return first + (ctrl ? "\n" : "\r");
  case Key::Escape: return first + "\x1b";
  case Key::Backspace: return first + (ctrl ? "\b" : "\x7f");
  case Key::Tab: return shift ? "\x1b[Z" : first + "\t";
  case Key::Up: return lettered('A');
  case Key::Down: return lettered('B');
  case Key::Right: return lettered('C');
  case Key::Left: return lettered('D');
  case Key::Home: return lettered('H');
  case Key::End: return lettered('F');
  case Key::Insert: return numbered(2);
  case Key::Delete: return numbered(3);
  case Key::PageUp: return numbered(5);
  case Key::PageDown: return numbered(6);
  default: break;
  }
  int f = 0;
  if (k == f1_as) f = 1;
  else if (k == f11_as) f = 11;
  else if (k == f12_as) f = 12;
  else if (k >= std::int64_t(Key::F1) && k <= std::int64_t(Key::F12)) f = int(k - std::int64_t(Key::F1)) + 1;
  if (f >= 1 && f <= 4) return lettered(char('P' + f - 1));
  constexpr int numbers[] = {15, 17, 18, 19, 20, 21, 23, 24};
  if (f >= 5) return numbered(numbers[f - 5]);

  // Ctrl with a letter is one of the first 32. With Alt too it is AltGr, which makes a letter of its own.
  if (ctrl && !alt) {
    if (key >= Key::A && key <= Key::Z) return std::string(1, char(1 + k - std::int64_t(Key::A)));
    if (key == Key::Space || key == Key::Num2) return std::string(1, '\0');
    if (key == Key::LeftBracket || key == Key::Num3) return "\x1b";
    if (key == Key::Backslash || key == Key::Num4) return "\x1c";
    if (key == Key::RightBracket || key == Key::Num5) return "\x1d";
    if (key == Key::Num6) return "\x1e";
    if (key == Key::Minus || key == Key::Slash) return "\x1f";
  }
  if (alt && !ctrl) { // no words come of it from Windows
    if (key >= Key::A && key <= Key::Z) return "\x1b" + std::string(1, char((shift ? 'A' : 'a') + k - std::int64_t(Key::A)));
    if (key >= Key::Num1 && key <= Key::Num9) return "\x1b" + std::string(1, char('1' + k - std::int64_t(Key::Num1)));
    if (key == Key::Num0) return "\x1b" "0";
    if (key == Key::Period) return "\x1b.";
    if (key == Key::Comma) return "\x1b,";
    if (key == Key::Slash) return "\x1b/";
  }
  return {};
}

std::string bytes_pasted(const std::string& words, const Screen& screen) {
  std::string out;
  for (std::size_t i = 0; i < words.size(); ++i) {
    const char c = words[i];
    if (c == '\r' && i + 1 < words.size() && words[i + 1] == '\n') continue;
    if (c == '\n' || c == '\r') out += '\r';
    else if (c == '\t' || (std::uint8_t(c) >= 0x20 && c != 0x7f)) out += c;
  }
  return screen.marks_pasted() ? "\x1b[200~" + out + "\x1b[201~" : out;
}

std::string bytes_of_mouse(MouseDoes what, int button, int x, int y, bool shift, bool ctrl, bool alt, const Screen& screen) {
  using Mouse = Screen::Mouse;
  if (screen.mouse() == Mouse::None || x < 0 || y < 0 || x >= screen.columns() || y >= screen.rows()) return {};
  if (what == MouseDoes::Move && (screen.mouse() == Mouse::Presses || (button < 0 && screen.mouse() != Mouse::Moves))) return {};
  int b = what == MouseDoes::WheelUp ? 64 : what == MouseDoes::WheelDown ? 65 : button < 0 ? 3 : button;
  if (!screen.mouse_in_numbers()) { // which button was let go is not said there, and nothing beyond what one byte tells
    if (what == MouseDoes::Up) b = 3;
    b += (what == MouseDoes::Move ? 32 : 0) + (shift ? 4 : 0) + (alt ? 8 : 0) + (ctrl ? 16 : 0);
    if (x > 222 || y > 222) return {};
    return std::string("\x1b[M") + char(32 + b) + char(33 + x) + char(33 + y);
  }
  b += (what == MouseDoes::Move ? 32 : 0) + (shift ? 4 : 0) + (alt ? 8 : 0) + (ctrl ? 16 : 0);
  return std::format("\x1b[<{};{};{}{}", b, x + 1, y + 1, what == MouseDoes::Up ? 'm' : 'M');
}

} // namespace terminal
