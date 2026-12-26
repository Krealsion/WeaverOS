#include "pane.hpp"
#include "editor.hpp"
#include "keys.hpp"
#include "line_words.hpp"

#include <zengine/words.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>

namespace terminal {

using namespace zen;

namespace {
/// The first sixteen colours, as Windows' own terminal has them; what is more is by the rule xterm has.
constexpr std::uint32_t sixteen[] = {0x0c0c0c, 0xc50f1f, 0x13a10e, 0xc19c00, 0x0037da, 0x881798, 0x3a96dd, 0xcccccc,
                                     0x767676, 0xe74856, 0x16c60c, 0xf9f1a5, 0x3b78ff, 0xb4009e, 0x61d6d6, 0xf2f2f2};
constexpr std::uint32_t own_ink = 0xcccccc, own_paper = 0x0c0c0c;

std::uint32_t mixed(int r, int g, int b) { return std::uint32_t(r << 16 | g << 8 | b); }
std::uint32_t numbered(int n) {
  if (n < 16) return sixteen[n];
  if (n >= 232) return mixed(8 + (n - 232) * 10, 8 + (n - 232) * 10, 8 + (n - 232) * 10);
  const auto part = [](int c) { return c ? 55 + c * 40 : 0; };
  n -= 16;
  return mixed(part(n / 36), part(n / 6 % 6), part(n % 6));
}
std::uint32_t colour(const Paint& p, std::uint32_t own) {
  return p.kind == Paint::Kind::Own ? own : p.kind == Paint::Kind::Number ? numbered(p.r) : mixed(p.r, p.g, p.b);
}
struct Colours {
  std::uint32_t ink, paper;
};
Colours colours_of(const Style& s) {
  Paint ink = s.ink;
  if (s.bold && ink.kind == Paint::Kind::Number && ink.r < 8) ink.r += 8; // as old programs mean it
  Colours c{colour(ink, own_ink), colour(s.paper, own_paper)};
  if (s.swapped) std::swap(c.ink, c.paper);
  if (s.faint) {
    const auto half = [&](int shift) { return ((c.ink >> shift & 255) + (c.paper >> shift & 255)) / 2 << shift; };
    c.ink = half(16) | half(8) | half(0);
  }
  if (s.hidden) c.ink = c.paper;
  return c;
}
bool plain(const Cell& c) { return c.letter.size() == 1 && c.wide == 0; }
} // namespace

Pane::Pane(std::string command, const Start& line, const std::filesystem::path& folder, std::function<void()> wake, Door* door)
    : _command(std::move(command)), _font(Font::on_machine("monospace")), _line(line), _folder(folder), _wake(std::move(wake)), _door(door) {
  if (!_font) _font = Font::basic();
}

std::string Pane::name() const {
  const auto words = words_of(_command);
  // `wsl htop` is htop, and `python tool.py` is tool.py.
  std::size_t i = 0;
  const std::string first = words.empty() ? "" : small(words[0].text);
  if (words.size() > 1 && (first == "wsl" || first == "python" || first == "cmd"))
    for (i = 1; i < words.size() && (words[i].text.starts_with('-') || words[i].text.starts_with('/')); ++i) {}
  std::string n = i < words.size() ? words[i].text : first;
  if (first == "cmd") n = n.substr(0, n.find(' ')); // `cmd /c "for ..."`: its first word
  n = n.substr(n.find_last_of("/\\") + 1);
  if (n.size() > 24) n.resize(24), n = detail::whole_text(n);
  return harmless(n);
}

void Pane::place(const Rectangle& box, double size) {
  _box = box, _size = size;
  _cell = {_font->advance(U'0', size), std::ceil(_font->line_height(size))};
  const int columns = std::clamp(int(box.width / _cell.x), 2, 500), rows = std::clamp(int(box.height / _cell.y), 1, 300);
  if (columns != _screen.columns() || rows != _screen.rows()) {
    _screen.resize(columns, rows);
    if (_program) _program->resize(columns, rows);
    _from = _to = {};
  }
  if (!_program) _program = std::make_unique<Program>(_line, columns, rows, _folder, _wake, std::exchange(_door, nullptr));
}

bool Pane::update(double dt) {
  if (!_program || _ended) return false;
  _ran += dt;
  // For so long and no longer: under one that never stops, the keys and the picture still have their turn.
  constexpr auto most = std::chrono::milliseconds(8);
  const auto began = std::chrono::steady_clock::now();
  const std::size_t past = _screen.past().size();
  const std::uint64_t went = _screen.went();
  bool said = false, more_to_come = false;
  do {
    const std::string now = _program->take(16 * 1024);
    more_to_come = !now.empty();
    if (now.empty()) break;
    said = true;
    ready_letters(now);
    _screen.write(now);
    _took_whole |= _screen.whole_screen();
  } while (std::chrono::steady_clock::now() - began < most);
  if (more_to_come && _wake) _wake(); // the rest is for the next step, also when nothing else wakes it
  if (const std::size_t more = std::size_t(_screen.went() - went); more > 0) { // what is read or chosen stays where it is
    if (_up > 0) _up = std::min(_screen.past().size(), _up + more);
    const int gone = int(past + more) - int(_screen.past().size());
    _from.row -= gone, _to.row -= gone;
    if (std::min(_from.row, _to.row) < 0) _from = _to = {};
  }
  _program->type(_screen.take_answers());
  for (const std::string& mark : _screen.take_marks()) {
    _shell.hears(mark, _word);
  }
  if (!_program->trouble().empty() && _ran > 0) _screen.write("\r\n" + _program->trouble() + "\r\n");
  _ended = _program->ended();
  return said || _ended;
}

void Pane::focus(bool on) {
  if (_program && _screen.wants_focus()) _program->type(on ? "\x1b[I" : "\x1b[O");
}

void Pane::hears(const Input& input, bool no_enter) {
  (void)input.typed(); // asked each time, or the system is not asked for words
  if (!_program) return;
  const bool shift = input.shift(), ctrl = input.ctrl(), alt = input.alt();
  std::string out;
  const std::vector<Stroke> strokes = strokes_of(input);
  for (std::size_t i = 0; i < strokes.size(); ++i) {
    const Stroke& s = strokes[i];
    // Its own few: words chosen are copied, the clipboard's pasted, and the past looked through.
    const bool mine = s.ctrl && s.shift && !s.alt;
    if (no_enter && (s.key == Key::Enter || s.key == Key::PadEnter)) continue;
    if (s.key == Key::None) {
      if (s.pasted.empty()) out += s.typed;
      else if (mine || !as_on_linux) out += bytes_pasted(s.pasted, _screen);
    } else if (mine && (s.key == Key::C || s.key == Key::V)) {
      if (s.key == Key::C && !s.again && !chosen().empty()) _copied = chosen();
    } else if (s.shift && !s.ctrl && s.key == Key::PageUp) {
      _up = std::min(_screen.past().size(), _up + std::size_t(_screen.rows() - 1));
    } else if (s.shift && !s.ctrl && s.key == Key::PageDown) {
      _up -= std::min(_up, std::size_t(_screen.rows() - 1));
    } else if (s.key < Key::LeftCtrl) {
      const Stroke* next = i + 1 < strokes.size() ? &strokes[i + 1] : nullptr;
      if (s.ctrl && s.key == Key::V && !as_on_linux && next && !next->pasted.empty()) continue; // it is what pastes there
      // Alt with a key makes no words, so where some come of it, it was AltGr, and they are all that was meant.
      out += bytes_of(s.key, s.shift, s.ctrl, s.alt && !(next && !next->typed.empty() && !s.ctrl), _screen);
    }
  }
  if (!out.empty()) _used = true, _up = 0, send(out);

  // The mouse.
  const Vector2 at = input.mouse() - _box.position();
  const int x = std::clamp(int(at.x / _cell.x), 0, _screen.columns() - 1), y = std::clamp(int(at.y / _cell.y), 0, _screen.rows() - 1);
  const bool over = _box.contains(input.mouse()), theirs = _screen.mouse() != Screen::Mouse::None && !shift && _up == 0;
  _wheel += over ? input.wheel().y : 0;
  for (; std::abs(_wheel) >= 1; _wheel -= _wheel > 0 ? 1 : -1) {
    const bool up = _wheel > 0;
    if (theirs) _program->type(bytes_of_mouse(up ? MouseDoes::WheelUp : MouseDoes::WheelDown, -1, x, y, shift, ctrl, alt, _screen));
    else if (_screen.whole_screen()) // it has no past: the wheel is its arrows, as `less` wants it
      for (int i = 0; i < 3; ++i) _program->type(bytes_of(up ? Key::Up : Key::Down, false, false, false, _screen));
    else _up = up ? std::min(_screen.past().size(), _up + 3) : _up - std::min<std::size_t>(_up, 3);
  }
  constexpr Mouse buttons[] = {Mouse::Left, Mouse::Middle, Mouse::Right};
  const int first_row = int(_screen.past().size() - _up);
  for (int b = 0; b < 3; ++b) {
    if (input.pressed(buttons[b]) && over) {
      if (theirs) _held = b, _used = true, _program->type(bytes_of_mouse(MouseDoes::Down, b, x, y, shift, ctrl, alt, _screen));
      else if (b == 0) _choosing = true, _from = _to = {first_row + y, x};
      else if (b == 1 && as_on_linux) _wants_picked = true;
    }
    if (input.released(buttons[b])) {
      if (_held == b) _held = -1, _program->type(bytes_of_mouse(MouseDoes::Up, b, x, y, shift, ctrl, alt, _screen));
      if (b == 0 && std::exchange(_choosing, false) && as_on_linux) _picked = chosen();
    }
  }
  if (_choosing) _to = {first_row + y, x};
  if ((x != _was_x || y != _was_y) && theirs && (over || _held >= 0)) _program->type(bytes_of_mouse(MouseDoes::Move, _held, x, y, shift, ctrl, alt, _screen));
  _was_x = x, _was_y = y;
}

void Pane::paste(const std::string& words) {
  if (!_program || words.empty()) return;
  _used = true, _up = 0, send(bytes_pasted(words, _screen));
}

void Pane::types(const std::string& words) {
  if (_program) _up = 0, send(bytes_pasted(words, _screen));
}

void Pane::enters() {
  if (_program) _used = true, _up = 0, send(bytes_of(Key::Enter, false, false, false, _screen));
}

void Pane::send(std::string_view bytes) {
  const std::size_t enter = bytes.find_last_of("\r\n");
  if (enter == std::string_view::npos) _touched = true;
  else _shell.at_prompt = false, _touched = enter + 1 < bytes.size();
  _program->type(bytes);
}
bool Pane::waits() const {
  if (!_program || _ended || !_shell.says || !_shell.at_prompt || _screen.whole_screen()) return false;
  if (!_touched) return true;
  // Typed, and taken out again: then just its prompt stands there, as it said it.
  bool behind = false;
  const std::string before = before_cursor(&behind);
  return !behind && _shell.prompt.find_first_not_of(' ') != std::string::npos && before == _shell.prompt;
}

std::string Pane::before_cursor(bool* behind) const {
  const Screen::Cursor& at = _screen.cursor();
  const auto words = [](const CellRow& row, int to) {
    std::string out;
    for (int x = 0; x < to && x < int(row.size()); ++x)
      if (const Cell& c = row[std::size_t(x)]; c.wide != 2) out += c.letter.empty() ? " " : c.letter;
    return out;
  };
  std::string out = words(_screen.row(at.y), at.x);
  // A row that is full to its last cell goes on in the next.
  for (int y = at.y - 1; y >= 0 && !_screen.row(y).empty() && (!_screen.row(y).back().letter.empty() || _screen.row(y).back().wide); --y) out = words(_screen.row(y), _screen.columns()) + out;
  if (behind) {
    const CellRow& row = _screen.row(at.y);
    *behind = false;
    for (int x = at.x; x < int(row.size()); ++x) *behind |= !row[std::size_t(x)].letter.empty() && row[std::size_t(x)].letter != " ";
  }
  return out;
}

Rectangle Pane::caret() const { return {_box.x + _screen.cursor().x * _cell.x, _box.y + _screen.cursor().y * _cell.y, _cell.x, _cell.y}; }

const Cell* Pane::cell(int row, int x) const {
  const int past = int(_screen.past().size());
  const CellRow* r = row < 0 || row >= past + _screen.rows() ? nullptr : row < past ? &_screen.past()[std::size_t(row)] : &_screen.row(row - past);
  return r && x >= 0 && x < int(r->size()) ? &(*r)[std::size_t(x)] : nullptr;
}

std::string Pane::chosen() const {
  const auto [a, b] = std::minmax(_from, _to);
  if (a == b) return {};
  std::string out;
  for (int row = a.row; row <= b.row; ++row) {
    std::string line;
    for (int x = row == a.row ? a.x : 0; x <= (row == b.row ? b.x : _screen.columns() - 1); ++x)
      if (const Cell* c = cell(row, x); c && c->wide != 2) line += c->letter.empty() ? " " : c->letter;
    while (line.ends_with(' ')) line.pop_back();
    out += (row > a.row ? "\n" : "") + line;
  }
  return out;
}

std::string Pane::said() const {
  std::string out;
  for (const CellRow& r : _screen.past()) out += Screen::words(r) + "\n";
  out += _screen.words();
  while (out.ends_with('\n')) out.pop_back();
  return out;
}

void Pane::draw(Graphics& g, bool in_front) const {
  const auto hex = [](std::uint32_t c) { return Color::hex(c); };
  g.fill_rectangle(_box, hex(own_paper));
  const auto only = g.clipped(_box);
  const auto fixed = g.font(mono);
  const int first = int(_screen.past().size() - std::min(_up, _screen.past().size()));
  const auto [a, b] = std::minmax(_from, _to);
  for (int y = 0; y < _screen.rows(); ++y) {
    const double top = _box.y + y * _cell.y;
    for (int x = 0; x < _screen.columns();) {
      const Cell* c = cell(first + y, x);
      if (!c) break;
      // As many as look alike are one: paper first, and then their letters.
      int end = x + 1;
      while (end < _screen.columns()) {
        const Cell* next = cell(first + y, end);
        if (!next || !(next->style == c->style)) break;
        ++end;
      }
      const Colours k = colours_of(c->style);
      const Rectangle run{_box.x + x * _cell.x, top, (end - x) * _cell.x, _cell.y};
      if (k.paper != own_paper) g.fill_rectangle(run, hex(k.paper));
      std::string words;
      int from = x;
      const auto say = [&](int to) {
        if (words.find_first_not_of(' ') != std::string::npos) g.draw_text(words, {_box.x + from * _cell.x, top}, _size, hex(k.ink));
        words.clear(), from = to;
      };
      for (int i = x; i < end; ++i) {
        const Cell& one = *cell(first + y, i);
        if (one.wide == 2) continue;
        if (one.letter.empty() || plain(one)) words += one.letter.empty() ? " " : one.letter;
        else { // it may be wider or narrower in another font: each at its own place
          say(i);
          words = one.letter;
          say(i + 1 + (one.wide == 1));
        }
      }
      say(end);
      if (c->style.underlined) g.fill_rectangle({run.x, run.bottom() - 2, run.width, 1}, hex(k.ink));
      if (c->style.struck) g.fill_rectangle({run.x, run.y + run.height / 2, run.width, 1}, hex(k.ink));
      x = end;
    }
    // What is chosen, over it all.
    if (a != b && first + y >= a.row && first + y <= b.row) {
      const int from = first + y == a.row ? a.x : 0, to = first + y == b.row ? b.x : _screen.columns() - 1;
      g.fill_rectangle({_box.x + from * _cell.x, top, (to - from + 1) * _cell.x, _cell.y}, colors::white.faded(0.3));
    }
  }
  const Screen::Cursor& at = _screen.cursor();
  if (at.shown && _up == 0 && !_ended) {
    const Cell* under = cell(first + at.y, at.x);
    const Rectangle box{_box.x + at.x * _cell.x, _box.y + at.y * _cell.y, _cell.x * (under && under->wide == 1 ? 2 : 1), _cell.y};
    if (!in_front) g.draw_rectangle(box, hex(own_ink), 1);
    else if (at.shape == Screen::Cursor::Shape::Line) g.fill_rectangle({box.x, box.y, 2, box.height}, hex(own_ink));
    else if (at.shape == Screen::Cursor::Shape::Under) g.fill_rectangle({box.x, box.bottom() - 3, box.width, 3}, hex(own_ink));
    else {
      g.fill_rectangle(box, hex(own_ink));
      if (under && !under->letter.empty()) g.draw_text(under->letter, box.position(), _size, hex(own_paper));
    }
  }
}

} // namespace terminal
