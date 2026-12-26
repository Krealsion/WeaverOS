#include "cells.hpp"

#include <algorithm>
#include <format>
#include <utility>

namespace terminal {

namespace {
struct Range {
  char32_t from, to;
};
/// Set on the letter before: marks, joiners, variation.
constexpr Range on_top[] = {{0x300, 0x36f}, {0x483, 0x489}, {0x591, 0x5bd}, {0x5bf, 0x5bf}, {0x5c1, 0x5c2}, {0x610, 0x61a}, {0x64b, 0x65f},
  {0x670, 0x670}, {0x6d6, 0x6dc}, {0x6df, 0x6e4}, {0x6e7, 0x6e8}, {0x6ea, 0x6ed}, {0x900, 0x902}, {0x93a, 0x93a}, {0x93c, 0x93c}, {0x941, 0x948},
  {0x94d, 0x94d}, {0xe31, 0xe31}, {0xe34, 0xe3a}, {0xe47, 0xe4e}, {0x1ab0, 0x1aff}, {0x1dc0, 0x1dff}, {0x200b, 0x200f}, {0x2028, 0x202e},
  {0x2060, 0x2064}, {0x2066, 0x206f}, {0x20d0, 0x20ff}, {0xfe00, 0xfe0f}, {0xfe20, 0xfe2f}, {0xfeff, 0xfeff}, {0x1f3fb, 0x1f3ff}, {0xe0100, 0xe01ef}};
constexpr Range two[] = {{0x1100, 0x115f}, {0x231a, 0x231b}, {0x2329, 0x232a}, {0x23e9, 0x23ec}, {0x23f0, 0x23f0}, {0x23f3, 0x23f3}, {0x25fd, 0x25fe},
  {0x2614, 0x2615}, {0x2648, 0x2653}, {0x267f, 0x267f}, {0x2693, 0x2693}, {0x26a1, 0x26a1}, {0x26aa, 0x26ab}, {0x26bd, 0x26be}, {0x26c4, 0x26c5},
  {0x26ce, 0x26ce}, {0x26d4, 0x26d4}, {0x26ea, 0x26ea}, {0x26f2, 0x26f3}, {0x26f5, 0x26f5}, {0x26fa, 0x26fa}, {0x26fd, 0x26fd}, {0x2705, 0x2705},
  {0x270a, 0x270b}, {0x2728, 0x2728}, {0x274c, 0x274c}, {0x274e, 0x274e}, {0x2753, 0x2755}, {0x2757, 0x2757}, {0x2795, 0x2797}, {0x27b0, 0x27b0},
  {0x27bf, 0x27bf}, {0x2b1b, 0x2b1c}, {0x2b50, 0x2b50}, {0x2b55, 0x2b55}, {0x2e80, 0x303e}, {0x3041, 0x33ff}, {0x3400, 0x4dbf}, {0x4e00, 0xa4cf},
  {0xa960, 0xa97f}, {0xac00, 0xd7a3}, {0xf900, 0xfaff}, {0xfe30, 0xfe6f}, {0xff00, 0xff60}, {0xffe0, 0xffe6}, {0x1f004, 0x1f004}, {0x1f0cf, 0x1f0cf},
  {0x1f18e, 0x1f18e}, {0x1f191, 0x1f19a}, {0x1f200, 0x1f320}, {0x1f32d, 0x1f335}, {0x1f337, 0x1f37c}, {0x1f37e, 0x1f393}, {0x1f3a0, 0x1f3ca},
  {0x1f3cf, 0x1f3d3}, {0x1f3e0, 0x1f3f0}, {0x1f3f4, 0x1f3f4}, {0x1f3f8, 0x1f43e}, {0x1f440, 0x1f440}, {0x1f442, 0x1f4fc}, {0x1f4ff, 0x1f53d},
  {0x1f54b, 0x1f54e}, {0x1f550, 0x1f567}, {0x1f57a, 0x1f57a}, {0x1f595, 0x1f596}, {0x1f5a4, 0x1f5a4}, {0x1f5fb, 0x1f64f}, {0x1f680, 0x1f6c5},
  {0x1f6cc, 0x1f6cc}, {0x1f6d0, 0x1f6d2}, {0x1f6d5, 0x1f6d7}, {0x1f6dc, 0x1f6df}, {0x1f6eb, 0x1f6ec}, {0x1f6f4, 0x1f6fc}, {0x1f7e0, 0x1f7eb},
  {0x1f90c, 0x1f93a}, {0x1f93c, 0x1f945}, {0x1f947, 0x1f9ff}, {0x1fa70, 0x1faff}, {0x20000, 0x3fffd}};
template <std::size_t N>
bool among(const Range (&all)[N], char32_t c) {
  const auto at = std::ranges::upper_bound(all, c, {}, &Range::from);
  return at != all && c <= (at - 1)->to;
}

void put(std::string& out, char32_t c) {
  if (c < 0x80) out += char(c);
  else if (c < 0x800) out += char(0xc0 | c >> 6), out += char(0x80 | (c & 0x3f));
  else if (c < 0x10000) out += char(0xe0 | c >> 12), out += char(0x80 | (c >> 6 & 0x3f)), out += char(0x80 | (c & 0x3f));
  else out += char(0xf0 | c >> 18), out += char(0x80 | (c >> 12 & 0x3f)), out += char(0x80 | (c >> 6 & 0x3f)), out += char(0x80 | (c & 0x3f));
}

/// The lines and corners of VT100's second set of letters, from '`' to '~'.
constexpr char32_t line_letters[] = U"\u25c6\u2592\u2409\u240c\u240d\u240a\u00b0\u00b1\u2424\u240b\u2518\u2510\u250c\u2514\u253c\u23ba\u23bb\u2500\u23bc\u23bd\u251c\u2524\u2534\u252c\u2502\u2264\u2265\u03c0\u2260\u00a3\u00b7";

constexpr std::size_t most_words = 4096;   ///< of a title and the like: the rest is passed over
constexpr std::size_t most_numbers = 32;
constexpr std::size_t most_answers = 4096; ///< to a program that asks and never reads
constexpr std::size_t most_letter = 32;    ///< bytes in one cell
} // namespace

int cells_of(char32_t c) {
  if (c < 0x300) return 1;
  return among(on_top, c) ? 0 : among(two, c) ? 2 : 1;
}

Screen::Screen(int columns, int rows) : _columns(std::clamp(columns, 1, kMost)), _rows(std::clamp(rows, 1, kMost)) { fresh(); }

void Screen::fresh() {
  _style = _saved_style = _saved_usual_style = {};
  _cursor = _saved = _saved_usual = {};
  _shown.assign(std::size_t(_rows), blank_row()), _kept.clear(), _past.clear();
  _top = 0, _bottom = _rows - 1;
  _wrap_next = _inserts = _origin = _other = _app_arrows = _mark_pasted = _wants_focus = _mouse_numbers = false;
  _lines[0] = _lines[1] = false, _charset = 0, _wraps = true, _mouse = Mouse::None;
  _tabs.assign(kMost, false);
  for (std::size_t i = 0; i < _tabs.size(); i += 8) _tabs[i] = true;
}

/// What erasing leaves: the paper of now, and none of the rest.
Cell Screen::blank() const {
  Cell c;
  c.style.paper = _style.paper;
  return c;
}

void Screen::resize(int columns, int rows) {
  columns = std::clamp(columns, 1, kMost), rows = std::clamp(rows, 1, kMost);
  if (columns == _columns && rows == _rows) return;
  const auto fit = [&](std::vector<CellRow>& all, Cursor& at, bool usual) {
    // Empty rows below the cursor go first; then rows go off the top, so that the cursor's stays.
    while (int(all.size()) > rows) {
      if (at.y < int(all.size()) - 1 && all.back() == CellRow(all.back().size())) all.pop_back();
      else {
        if (usual) _past.push_back(std::move(all.front()));
        all.erase(all.begin()), at.y = std::max(0, at.y - 1);
      }
    }
    while (_past.size() > kPast) _past.pop_front();
    for (CellRow& r : all) {
      const std::size_t was = r.size();
      r.resize(std::size_t(columns));
      if (std::size_t(columns) < was && r.back().wide == 1) r.back() = {}; // its other half is gone
    }
    while (int(all.size()) < rows) all.emplace_back(std::size_t(columns));
    at.x = std::min(at.x, columns - 1), at.y = std::min(at.y, rows - 1);
  };
  fit(_shown, _cursor, !_other);
  if (_other) fit(_kept, _saved_usual, true);
  _columns = columns, _rows = rows, _top = 0, _bottom = rows - 1, _wrap_next = false;
  _saved.x = std::min(_saved.x, columns - 1), _saved.y = std::min(_saved.y, rows - 1);
  ++_changes;
}

std::string Screen::words(const CellRow& row) {
  std::string out;
  std::size_t end = 0;
  for (const Cell& c : row) {
    if (c.wide == 2) continue;
    out += c.letter.empty() ? " " : c.letter;
    if (!c.letter.empty() && c.letter != " ") end = out.size();
  }
  out.resize(end);
  return out;
}
std::string Screen::words() const {
  std::string out;
  for (const CellRow& r : _shown) out += words(r) + "\n";
  return out;
}

// ---- bytes ----

void Screen::write(std::string_view bytes) {
  ++_changes;
  for (const char c : bytes) {
    const auto b = std::uint8_t(c);
    if (_utf8_wants > 0) { // the rest of a letter
      if ((b & 0xc0) == 0x80) {
        _utf8 += c;
        if (_utf8.size() < _utf8_wants) continue;
        char32_t l = std::uint8_t(_utf8[0]) & (0xff >> (_utf8_wants + 1));
        for (std::size_t i = 1; i < _utf8.size(); ++i) l = l << 6 | (std::uint8_t(_utf8[i]) & 0x3f);
        const std::size_t least = _utf8_wants == 2 ? 0x80 : _utf8_wants == 3 ? 0x800 : 0x10000;
        const bool good = l >= least && l <= 0x10ffff && !(l >= 0xd800 && l < 0xe000);
        _utf8.clear(), _utf8_wants = 0;
        letter(good ? l : U'\ufffd');
        continue;
      }
      _utf8.clear(), _utf8_wants = 0;
      letter(U'\ufffd'); // it broke off; this byte begins something else
    }
    // What ends or breaks off a sequence, wherever it stands.
    if (b == 0x18 || b == 0x1a) {
      _in = In::Ground;
      continue;
    }
    if (_in == In::Words || _in == In::WordsEnd) {
      if (_in == In::WordsEnd) {
        said_words(), _in = In::Ground;
        if (c == '\\') continue;
        _in = In::Escape, _mark = _between = 0;
        escape(c);
        continue;
      }
      if (b == 0x07 && _words_kind == ']') said_words(), _in = In::Ground;
      else if (b == 0x1b) _in = In::WordsEnd;
      else if (_held.size() < most_words) _held += c;
      continue;
    }
    if (b == 0x1b) {
      _in = In::Escape, _between = 0;
      continue;
    }
    if (b < 0x20) {
      control(c);
      continue;
    }
    switch (_in) {
    case In::Escape: escape(c); break;
    case In::Charset:
      _lines[_between == ')'] = c == '0';
      _in = In::Ground;
      break;
    case In::Sequence:
      if (b >= '0' && b <= '9') {
        if (_numbers.empty()) _numbers.push_back(-1);
        int& n = _numbers.back();
        n = std::min(99999, std::max(n, 0) * 10 + (b - '0'));
      } else if (c == ';' || c == ':') {
        if (_numbers.empty()) _numbers.push_back(-1);
        if (_numbers.size() < most_numbers) _numbers.push_back(-1);
        else _numbers.back() = -1;
        if (c == ':') _parts |= 1u << (_numbers.size() - 1);
      } else if (b >= '<' && b <= '?') _mark = c;
      else if (b >= 0x20 && b < 0x30) _between = c;
      else if (b >= 0x40 && b < 0x7f) _in = In::Ground, sequence(c);
      else _in = In::Ground;
      break;
    default:
      if (b < 0x80) {
        if (b != 0x7f) letter(b);
      } else if (b >= 0xc2 && b < 0xf5) _utf8 = c, _utf8_wants = b < 0xe0 ? 2 : b < 0xf0 ? 3 : 4;
      else letter(U'\ufffd');
    }
  }
}

void Screen::control(char c) {
  switch (c) {
  case '\a': ++_bells; break;
  case '\b':
    if (_cursor.x > 0) --_cursor.x;
    _wrap_next = false;
    break;
  case '\t': {
    int x = _cursor.x + 1;
    while (x < _columns - 1 && !_tabs[std::size_t(x)]) ++x;
    to(std::min(x, _columns - 1), _cursor.y);
    break;
  }
  case '\n': case '\v': case '\f': line_down(); break;
  case '\r': _cursor.x = 0, _wrap_next = false; break;
  case 14: _charset = 1; break;
  case 15: _charset = 0; break;
  default: break;
  }
}

void Screen::escape(char c) {
  _in = In::Ground;
  switch (c) {
  case '[': _in = In::Sequence, _numbers.clear(), _mark = _between = 0, _parts = 0; break;
  case ']': case 'P': case '_': case '^': case 'X': _in = In::Words, _words_kind = c, _held.clear(); break;
  case '(': case ')': _in = In::Charset, _between = c; break;
  case '*': case '+': case '#': case '%': case ' ': _in = In::Charset, _between = '*'; break; // one more follows, and is passed over
  case '7': _saved = _cursor, _saved_style = _style; break;
  case '8': {
    const bool shown = _cursor.shown;
    const auto shape = _cursor.shape;
    _cursor = _saved, _cursor.shown = shown, _cursor.shape = shape, _style = _saved_style, _wrap_next = false;
    break;
  }
  case 'D': line_down(); break;
  case 'E': _cursor.x = 0, line_down(); break;
  case 'M': line_up(); break;
  case 'H': _tabs[std::size_t(_cursor.x)] = true; break;
  case 'c': fresh(); break;
  default: break; // '=' and '>', the pad's keys, and what is not known
  }
}

// ---- letters ----

/// A letter that takes two cells, one half of which is written over, leaves nothing of itself.
void Screen::mend_wide(int y, int x) {
  CellRow& r = _shown[std::size_t(y)];
  if (x < 0 || x >= _columns) return;
  Cell& here = r[std::size_t(x)];
  if (here.wide == 0) return;
  const int other = here.wide == 1 ? x + 1 : x - 1;
  if (other >= 0 && other < _columns) r[std::size_t(other)].letter.clear(), r[std::size_t(other)].wide = 0;
  here.letter.clear(), here.wide = 0;
}

void Screen::letter(char32_t c) {
  if (_in != In::Ground) _in = In::Ground;
  if (_lines[_charset] && c >= U'`' && c <= U'~') c = line_letters[c - U'`'];
  int wide = cells_of(c);
  if (wide == 0) { // onto the one before
    int x = _wrap_next ? _cursor.x : _cursor.x - 1;
    if (x < 0) return;
    if (_shown[std::size_t(_cursor.y)][std::size_t(x)].wide == 2) --x;
    Cell& before = _shown[std::size_t(_cursor.y)][std::size_t(x)];
    if (before.letter.empty()) before.letter = " ";
    if (before.letter.size() < most_letter) put(before.letter, c);
    return;
  }
  if (wide > _columns) wide = 1;
  if (_wrap_next || _cursor.x + wide > _columns) {
    if (_wraps) _cursor.x = 0, line_down();
    else _cursor.x = _columns - wide;
    _wrap_next = false;
  }
  CellRow& r = _shown[std::size_t(_cursor.y)];
  if (_inserts) {
    mend_wide(_cursor.y, _cursor.x);
    r.insert(r.begin() + _cursor.x, std::size_t(wide), blank());
    r.resize(std::size_t(_columns));
    if (r.back().wide == 1) r.back() = blank();
  }
  for (int i = 0; i < wide; ++i) mend_wide(_cursor.y, _cursor.x + i);
  Cell& cell = r[std::size_t(_cursor.x)];
  cell.letter.clear(), put(cell.letter, c);
  cell.style = _style, cell.wide = wide == 2;
  if (wide == 2) r[std::size_t(_cursor.x + 1)] = {"", _style, 2};
  _last = c;
  _cursor.x += wide;
  if (_cursor.x >= _columns) _cursor.x = _columns - 1, _wrap_next = true; // it wraps when the next one comes
}

void Screen::to(int x, int y) {
  _cursor.x = std::clamp(x, 0, _columns - 1), _cursor.y = std::clamp(y, 0, _rows - 1), _wrap_next = false;
}
void Screen::line_down() {
  _wrap_next = false;
  if (_cursor.y == _bottom) scroll(_top, _bottom, 1);
  else if (_cursor.y < _rows - 1) ++_cursor.y;
}
void Screen::line_up() {
  _wrap_next = false;
  if (_cursor.y == _top) scroll(_top, _bottom, -1);
  else if (_cursor.y > 0) --_cursor.y;
}
void Screen::scroll(int top, int bottom, int by) {
  const int tall = bottom - top + 1, n = std::min(std::abs(by), tall);
  const auto first = _shown.begin() + top, last = _shown.begin() + bottom + 1;
  if (by > 0) {
    if (top == 0 && !_other)
      for (int i = 0; i < n; ++i) {
        _past.push_back(std::move(_shown[std::size_t(i)])), ++_went;
        if (_past.size() > kPast) _shown[std::size_t(i)] = std::move(_past.front()), _past.pop_front(); // its room is used again
      }
    std::rotate(first, first + n, last);
    std::fill(last - n, last, blank_row());
  } else if (by < 0) {
    std::rotate(first, last - n, last);
    std::fill(first, first + n, blank_row());
  }
}
void Screen::erase(int y, int from, int to) {
  from = std::max(from, 0), to = std::min(to, _columns);
  if (from >= to) return;
  mend_wide(y, from), mend_wide(y, to - 1);
  CellRow& r = _shown[std::size_t(y)];
  std::fill(r.begin() + from, r.begin() + to, blank());
}

// ---- sequences ----

int Screen::number(std::size_t i, int otherwise) const {
  return i < _numbers.size() && _numbers[i] > 0 ? _numbers[i] : otherwise;
}

void Screen::sequence(char last) {
  const int n = number(0, 1), y = _cursor.y, x = _cursor.x;
  CellRow& row = _shown[std::size_t(y)];
  if (_mark == '?') {
    if (last == 'h' || last == 'l')
      for (const int which : _numbers) private_mode(which, last == 'h');
    else if (last == 'n' && number(0, 0) == 6 && _answers.size() < most_answers) _answers += std::format("\x1b[?{};{}R", y + 1, x + 1);
    return;
  }
  if (_mark == '>') {
    if (last == 'c' && _answers.size() < most_answers) _answers += "\x1b[>0;10;1c";
    return;
  }
  if (_mark) return;
  if (_between == ' ' && last == 'q') {
    const int s = number(0, 1);
    _cursor.shape = s <= 2 ? Cursor::Shape::Block : s <= 4 ? Cursor::Shape::Under : Cursor::Shape::Line;
    return;
  }
  if (_between == '!' && last == 'p') { // a soft reset
    _style = {}, _top = 0, _bottom = _rows - 1, _origin = _inserts = _app_arrows = false, _wraps = _cursor.shown = true;
    return;
  }
  if (_between) return;
  switch (last) {
  case 'A': to(x, std::max(y - n, y >= _top ? _top : 0)); break;
  case 'B': case 'e': to(x, std::min(y + n, y <= _bottom ? _bottom : _rows - 1)); break;
  case 'C': case 'a': to(x + n, y); break;
  case 'D': to(x - n, y); break;
  case 'E': to(0, std::min(y + n, y <= _bottom ? _bottom : _rows - 1)); break;
  case 'F': to(0, std::max(y - n, y >= _top ? _top : 0)); break;
  case 'G': case '`': to(n - 1, y); break;
  case 'd': to(x, n - 1 + (_origin ? _top : 0)); break;
  case 'H': case 'f': to(number(1, 1) - 1, n - 1 + (_origin ? _top : 0)); break;
  case 'I': for (int i = 0; i < std::min(n, _columns); ++i) control('\t'); break;
  case 'Z': {
    int to_x = x;
    for (int i = 0; i < std::min(n, _columns) && to_x > 0; ++i)
      do --to_x; while (to_x > 0 && !_tabs[std::size_t(to_x)]);
    to(to_x, y);
    break;
  }
  case 'J': {
    const int what = number(0, 0);
    if (what == 0) erase(y, x, _columns);
    if (what == 1) erase(y, 0, x + 1);
    if (what == 3) _past.clear();
    for (int i = what == 0 ? y + 1 : 0; i < (what == 1 ? y : _rows) && what < 3; ++i) erase(i, 0, _columns);
    _wrap_next = false;
    break;
  }
  case 'K': {
    const int what = number(0, 0);
    erase(y, what == 0 ? x : 0, what == 1 ? x + 1 : _columns);
    _wrap_next = false;
    break;
  }
  case 'X': erase(y, x, x + n); break;
  case '@': {
    const auto k = std::size_t(std::min(n, _columns - x));
    mend_wide(y, x);
    row.insert(row.begin() + x, k, blank());
    row.resize(std::size_t(_columns));
    if (row.back().wide == 1) row.back() = blank();
    break;
  }
  case 'P': {
    const int k = std::min(n, _columns - x);
    mend_wide(y, x), mend_wide(y, x + k - 1);
    row.erase(row.begin() + x, row.begin() + x + k);
    row.resize(std::size_t(_columns), blank());
    break;
  }
  case 'L': if (y >= _top && y <= _bottom) scroll(y, _bottom, -n), _cursor.x = 0; break;
  case 'M':
    if (y >= _top && y <= _bottom) {
      // Lines taken out in the middle went off no top.
      const bool other = std::exchange(_other, true);
      scroll(y, _bottom, n);
      _other = other, _cursor.x = 0;
    }
    break;
  case 'S': scroll(_top, _bottom, n); break;
  case 'T': if (_numbers.size() <= 1) scroll(_top, _bottom, -n); break;
  case 'b': for (int i = 0; i < std::min(n, _columns); ++i) letter(_last); break;
  case 'm': styles(); break;
  case 'r': {
    const int top = n - 1, bottom = std::min(number(1, _rows), _rows) - 1;
    if (top < bottom) _top = top, _bottom = bottom, to(0, _origin ? _top : 0);
    break;
  }
  case 's': _saved = _cursor, _saved_style = _style; break;
  case 'u': to(_saved.x, _saved.y); break;
  case 'g':
    if (number(0, 0) == 0) _tabs[std::size_t(x)] = false;
    else if (number(0, 0) == 3) std::fill(_tabs.begin(), _tabs.end(), false);
    break;
  case 'h': case 'l':
    for (const int which : _numbers)
      if (which == 4) _inserts = last == 'h';
    break;
  case 'n':
    if (_answers.size() < most_answers) {
      if (number(0, 0) == 5) _answers += "\x1b[0n";
      if (number(0, 0) == 6) _answers += std::format("\x1b[{};{}R", y - (_origin ? _top : 0) + 1, x + 1);
    }
    break;
  case 'c':
    if (number(0, 0) == 0 && _answers.size() < most_answers) _answers += "\x1b[?62;22c";
    break;
  default: break;
  }
}

void Screen::private_mode(int which, bool on) {
  const auto other = [&](bool cursor_too) {
    if (on == _other) return;
    if (on) {
      if (cursor_too) _saved_usual = _cursor, _saved_usual_style = _style;
      _kept = std::exchange(_shown, std::vector<CellRow>(std::size_t(_rows), blank_row()));
      _other = true;
    } else {
      _shown = std::exchange(_kept, {});
      _other = false;
      if (cursor_too) {
        const bool shown = _cursor.shown;
        _cursor = _saved_usual, _cursor.shown = shown, _style = _saved_usual_style;
      }
    }
    _top = 0, _bottom = _rows - 1, _wrap_next = false;
  };
  switch (which) {
  case 1: _app_arrows = on; break;
  case 6: _origin = on, to(0, on ? _top : 0); break;
  case 7: _wraps = on; break;
  case 25: _cursor.shown = on; break;
  case 47: case 1047: other(false); break;
  case 1048: on ? void((_saved = _cursor, _saved_style = _style)) : to(_saved.x, _saved.y); break;
  case 1049: other(true); break;
  case 1000: _mouse = on ? Mouse::Presses : Mouse::None; break;
  case 1002: _mouse = on ? Mouse::Drags : Mouse::None; break;
  case 1003: _mouse = on ? Mouse::Moves : Mouse::None; break;
  case 1004: _wants_focus = on; break;
  case 1006: _mouse_numbers = on; break;
  case 2004: _mark_pasted = on; break;
  default: break;
  }
}

void Screen::styles() {
  if (_numbers.empty()) _numbers.push_back(0);
  const auto part_of = [&](std::size_t i) { return i < _numbers.size() && (_parts >> i & 1) != 0; }; // of the number before it
  const auto mixed = [&](std::size_t& i) -> Paint {
    const int kind = i + 1 < _numbers.size() ? _numbers[i + 1] : -1;
    const auto part = [&](std::size_t at) { return std::uint8_t(std::clamp(at < _numbers.size() ? _numbers[at] : 0, 0, 255)); };
    if (kind == 5) return i += 2, Paint{Paint::Kind::Number, part(i)};
    if (kind == 2) {
      // Written with colons it may name a kind of colour space before the three.
      const std::size_t skip = part_of(i + 5) ? 1 : 0;
      i += 4 + skip;
      return {Paint::Kind::Mixed, part(i - 2), part(i - 1), part(i)};
    }
    return i = _numbers.size(), Paint{};
  };
  for (std::size_t i = 0; i < _numbers.size(); ++i) {
    const int n = std::max(_numbers[i], 0);
    const auto number = [](int c) { return Paint{Paint::Kind::Number, std::uint8_t(c)}; };
    if (n == 0) _style = {};
    else if (n == 1) _style.bold = true;
    else if (n == 2) _style.faint = true;
    else if (n == 3) _style.italic = true;
    else if (n == 4) {
      _style.underlined = !(part_of(i + 1) && _numbers[i + 1] == 0);
      while (part_of(i + 1)) ++i; // 4:3 and the like: how it is underlined
    } else if (n == 21) _style.underlined = true;
    else if (n == 7) _style.swapped = true;
    else if (n == 8) _style.hidden = true;
    else if (n == 9) _style.struck = true;
    else if (n == 22) _style.bold = _style.faint = false;
    else if (n == 23) _style.italic = false;
    else if (n == 24) _style.underlined = false;
    else if (n == 27) _style.swapped = false;
    else if (n == 28) _style.hidden = false;
    else if (n == 29) _style.struck = false;
    else if (n >= 30 && n <= 37) _style.ink = number(n - 30);
    else if (n >= 40 && n <= 47) _style.paper = number(n - 40);
    else if (n >= 90 && n <= 97) _style.ink = number(n - 90 + 8);
    else if (n >= 100 && n <= 107) _style.paper = number(n - 100 + 8);
    else if (n == 39) _style.ink = {};
    else if (n == 49) _style.paper = {};
    else if (n == 38) _style.ink = mixed(i);
    else if (n == 48) _style.paper = mixed(i);
    else if (n == 58) (void)mixed(i); // of the line under it
  }
}

std::string Screen::before_cursor(bool* behind) const {
  const Cursor& at = _cursor;
  const auto words = [](const CellRow& cells, int to) {
    std::string out;
    for (int x = 0; x < to && x < int(cells.size()); ++x)
      if (const Cell& c = cells[std::size_t(x)]; c.wide != 2) out += c.letter.empty() ? " " : c.letter;
    return out;
  };
  std::string out = words(row(at.y), at.x);
  // A row that is full to its last cell goes on in the next.
  for (int y = at.y - 1; y >= 0 && !row(y).empty() && (!row(y).back().letter.empty() || row(y).back().wide); --y) out = words(row(y), columns()) + out;
  if (behind) {
    const CellRow& cells = row(at.y);
    *behind = false;
    for (int x = at.x; x < int(cells.size()); ++x) *behind |= !cells[std::size_t(x)].letter.empty() && cells[std::size_t(x)].letter != " ";
  }
  return out;
}

/// The words of a sequence that carries some: only a title is taken. A clipboard, a colour of the
/// screen's own or a link is not a program's to set here.
void Screen::said_words() {
  if (_words_kind != ']') return;
  const std::size_t semi = _held.find(';');
  const std::string which = _held.substr(0, semi);
  if (semi != std::string::npos && (which == "0" || which == "2")) _title = _held.substr(semi + 1, 200);
  if (semi != std::string::npos && which == "9977" && _marks.size() < 200) _marks.push_back({_held.substr(semi + 1), before_cursor()}); // one that says so all day long is no shell's
}

} // namespace terminal
