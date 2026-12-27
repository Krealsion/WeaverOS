#include "editor.hpp"
#include "cells.hpp"
#include "keys.hpp"
#include "look.hpp"
#include "window.hpp"

#include <zengine/font.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>

namespace terminal {

using namespace zen;

namespace {
bool begins(char c) { return (std::uint8_t(c) & 0xc0) != 0x80; } // a letter, and not the rest of one
std::size_t before(const std::string& s, std::size_t at) {
  while (at > 0 && !begins(s[--at])) {}
  return at;
}
std::size_t after(const std::string& s, std::size_t at) {
  if (at < s.size()) ++at;
  while (at < s.size() && !begins(s[at])) ++at;
  return at;
}
std::size_t count(std::string_view s) { return std::size_t(std::ranges::count_if(s, begins)); }
/// How many cells they take: some letters take two, and some are set on the one before.
std::size_t cells(std::string_view s) {
  std::size_t out = 0;
  for (std::size_t at = 0; at < s.size();) out += std::size_t(cells_of(Font::next_two(s, at).first));
  return out;
}
/// The byte nearest to `x` along the words of [from, to), as the font draws them.
std::size_t nearest(const std::string& s, std::size_t from, std::size_t to, double x, const Font& font, double size) {
  std::size_t at = from;
  double end = 0;
  while (at < to) {
    const std::size_t next = after(s, at);
    const double wide = font.width(std::string_view(s).substr(from, next - from), size) - end;
    if (x < end + wide / 2) break;
    end += wide, at = std::min(next, to);
  }
  return at;
}
/// The byte `letters` letters on from `from`, and no further than `to`.
std::size_t on_from(const std::string& s, std::size_t from, std::size_t letters, std::size_t to) {
  while (letters-- > 0 && from < to) from = after(s, from);
  return std::min(from, to);
}
std::size_t word(const std::string& s, std::size_t at, bool forward) {
  const auto space = [&](std::size_t i) { return s[i] == ' ' || s[i] == '\n' || s[i] == '\t'; };
  if (forward) {
    while (at < s.size() && !space(at)) ++at;
    while (at < s.size() && space(at)) ++at;
  } else {
    while (at > 0 && space(at - 1)) --at;
    while (at > 0 && !space(at - 1)) --at;
  }
  return at;
}
} // namespace

namespace {
/// The first font of a collection (.ttc) as one by itself, which is what Zengine reads: its table of
/// contents put in front, and all it points to moved on by as much.
std::string first_of(const std::string& all) {
  const auto at = [&](std::size_t i, int bytes) {
    std::uint32_t v = 0;
    for (int b = 0; b < bytes; ++b) v = v << 8 | (i + b < all.size() ? std::uint8_t(all[i + std::size_t(b)]) : 0);
    return v;
  };
  if (!all.starts_with("ttcf")) return all;
  const std::size_t from = at(12, 4), tables = at(from + 4, 2), head = 12 + tables * 16;
  if (from + head > all.size()) return {};
  std::string out = all.substr(from, head);
  for (std::size_t t = 0; t < tables; ++t) {
    const std::uint32_t to = at(from + 12 + t * 16 + 8, 4) + std::uint32_t(head);
    for (int b = 0; b < 4; ++b) out[12 + t * 16 + 8 + std::size_t(b)] = char(to >> (24 - 8 * b));
  }
  return out + all;
}
} // namespace

void ready_letters(std::string_view words) {
  static bool ready = false;
  if (ready) return;
  for (std::size_t at = 0; at < words.size() && !ready;) {
    const char32_t c = Font::next_two(words, at).first;
    ready = (c >= 0x1100 && c < 0x1200) || (c >= 0x2e80 && c < 0xa4d0) || (c >= 0xac00 && c < 0xd7b0) || (c >= 0xf900 && c < 0xfb00) || (c >= 0xff00 && c < 0xfff0) || (c >= 0x20000 && c < 0x40000);
  }
  if (!ready) return;
  // Chinese, Japanese and Korean: by their files, as collections go by no name in Zengine. On Linux those that it can read:
  // what most desktops come with, Noto's, is drawn in another way (CFF).
  const std::filesystem::path fonts = std::filesystem::path(Font::machine_file("Arial")).parent_path();
  for (const char* file : {"msyh.ttc", "msgothic.ttc", "malgun.ttf", "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf", "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
                           "/usr/share/fonts/truetype/fonts-japanese-gothic.ttf", "/usr/share/fonts/truetype/nanum/NanumGothic.ttf"}) {
    std::ifstream in(fonts / file, std::ios::binary);
    if (in) Font::add_fallback(Font::from_bytes(first_of(std::string(std::istreambuf_iterator<char>(in), {}))));
  }
}

std::vector<std::pair<std::size_t, std::size_t>> broken(const std::string& text, std::size_t letters) {
  std::vector<std::pair<std::size_t, std::size_t>> out;
  std::size_t from = 0;
  while (true) {
    const std::size_t end = std::min(text.find('\n', from), text.size());
    while (cells(std::string_view(text).substr(from, end - from)) > letters) {
      std::size_t cut = from;
      for (std::size_t took = 0; cut < end;) {
        std::size_t next = cut;
        took += std::size_t(cells_of(Font::next_two(text, next).first));
        if (took > letters && cut > from) break;
        cut = next;
      }
      // Between words where there is a place, so that a word is not cut when it need not be; where it is narrow, at any place.
      const std::size_t gap = text.rfind(' ', cut);
      if (gap != std::string::npos && gap > from && gap + 1 < end && (letters < 40 || cut - gap < letters / 2)) cut = gap + 1;
      out.emplace_back(from, cut);
      from = cut;
    }
    out.emplace_back(from, end);
    if (end == text.size()) return out;
    from = end + 1;
  }
}

std::vector<Hung> hung(const std::string& text, std::size_t letters) {
  std::vector<Hung> out;
  for (std::size_t from = 0; from <= text.size();) {
    const std::size_t end = std::min(text.find('\n', from), text.size());
    const std::string line = text.substr(from, end - from);
    if (cells(line) <= letters) out.push_back({from, end, 0});
    else {
      const std::size_t begins = std::min(line.find_first_not_of(' '), line.size()), gap = line.find("  ", begins);
      std::size_t in = begins ? begins + 2 : 0;
      if (gap != std::string::npos)
        if (const std::size_t on = line.find_first_not_of(' ', gap); on != std::string::npos) in = cells(std::string_view(line).substr(0, on));
      if (in > letters * 3 / 5) in = begins; // too little would be left for the words
      const std::size_t first = broken(line, letters).front().second;
      out.push_back({from, from + first, 0});
      for (const auto& [a, b] : broken(line.substr(first), letters - in)) out.push_back({from + first + a, from + first + b, in});
    }
    from = end + 1;
  }
  return out;
}

// ---- the line ----

void LineEditor::set(std::string words) {
  ready_letters(words);
  if (std::exchange(_handed, false)) _undo.forget();
  else if (!_text->empty() && *_text != words) _undo.before(state(), Undo::By::Whole);
  *_text = std::move(words);
  _caret = _anchor = _text->size(), _blink = 0;
  _undo.after(_caret);
}
void LineEditor::hand(std::string words) {
  set(std::move(words));
  _undo.forget(), _handed = true;
}
void LineEditor::turn_to(std::string* text) {
  if (text == _text) return;
  _text = text, _undo.forget(), _handed = false, _waits.clear();
  ready_letters(*_text);
  _caret = _anchor = _text->size(), _blink = 0;
}
double LineEditor::fit_height(double width) {
  return tall() * double(std::min<std::size_t>(broken(*_text, across(width)).size(), 8));
}
void LineEditor::changed() {
  _blink = 0;
  if (on_change) on_change();
}
void LineEditor::erase_chosen() {
  const auto [from, to] = std::minmax(_caret, _anchor);
  _text->erase(from, to - from);
  _caret = _anchor = from;
}
void LineEditor::type(std::string_view words) {
  std::string in;
  for (const char c : words) // a new line is one, however it is written
    if (c != '\r') in += c;
  ready_letters(in);
  // One letter, whatever its bytes; more came at once, as pasted words do.
  const bool one = std::ranges::count_if(in, [](char c) { return (std::uint8_t(c) & 0xc0) != 0x80; }) == 1;
  if (!in.empty() || _caret != _anchor) _undo.before(state(), one ? Undo::By::Typing : Undo::By::Whole, in);
  erase_chosen();
  _text->insert(_caret, in);
  _caret = _anchor = _caret + in.size();
  _undo.after(_caret);
  changed();
}
void LineEditor::move(std::size_t to, bool choosing) {
  _caret = to, _blink = 0;
  if (!choosing) _anchor = to;
}

bool LineEditor::on_keys(const Input& input) {
  // In their order. An Enter that came with letters before it in this same step waits for the next, as the row under the
  // line has not said yet what those come to; and so does what came after it.
  std::vector<Stroke> now = std::exchange(_waits, {});
  const std::vector<Stroke> more = strokes_of(input);
  _heard = more;
  now.insert(now.end(), more.begin(), more.end());
  if (now.empty()) return !input.ctrl() || input.alt();
  bool all = true, wrote = false; // all of it was the line's
  for (std::size_t i = 0; i < now.size(); ++i) {
    const Stroke& s = now[i];
    const bool enter = s.key == Key::Enter || s.key == Key::PadEnter;
    if (enter && wrote && !s.shift) {
      _waits.assign(now.begin() + std::ptrdiff_t(i), now.end());
      return true;
    }
    const std::string before = *_text;
    all &= does(s);
    wrote |= before != *_text;
    if (enter && !s.shift && i + 1 < now.size()) { // the next line is one of its own
      _waits.assign(now.begin() + std::ptrdiff_t(i) + 1, now.end());
      return true;
    }
  }
  return all;
}

/// Whether it is used up with that.
bool LineEditor::does(const Stroke& s) {
  if (deaf) return false;
  const bool shift = s.shift, ctrl = s.ctrl && !s.alt;
  _caret = std::min(_caret, _text->size()), _anchor = std::min(_anchor, _text->size());
  const auto [from, to] = std::minmax(_caret, _anchor);
  if (!s.typed.empty()) return type(s.typed), !ctrl;
  if (!s.pasted.empty()) return type(s.pasted), !ctrl;
  // What is chosen in the line is copied from it, whatever else that key does; and Tab by itself would go from part to part.
  if (s.key != Key::Tab && !(s.key == Key::C && from != to) && not_mine && not_mine(s)) return false;
  if (ctrl && (s.key == back_key || s.key == forth_key)) {
    Undo::State now = state();
    if (!_undo.go(shift || s.key == forth_key, now)) return false;
    *_text = std::move(now.text), _caret = now.caret, _anchor = now.anchor;
    return changed(), false;
  }
  switch (s.key) {
  case Key::Enter: case Key::PadEnter:
    if (s.again) return !ctrl; // a key held down enters nothing
    if (shift) type("\n");
    else if (!ctrl && on_enter) on_enter();
    return !ctrl; // Ctrl+Enter is the window's
  case Key::Tab:
    if (s.again) return true;
    if (!ctrl && on_tab) on_tab();
    return true;
  case Key::Escape: case Key::PageUp: case Key::PageDown: return false;
  case Key::Left: move(from != to && !shift ? from : ctrl ? word(*_text, _caret, false) : before(*_text, _caret), shift); break;
  case Key::Right: move(from != to && !shift ? to : ctrl ? word(*_text, _caret, true) : after(*_text, _caret), shift); break;
  case Key::Home: move(0, shift); break;
  case Key::End: move(_text->size(), shift); break;
  case Key::Up: case Key::Down: {
    const int by = s.key == Key::Up ? -1 : 1;
    const auto rows = broken(*_text, across(box().width));
    std::size_t row = 0;
    while (row + 1 < rows.size() && _caret >= rows[row + 1].first) ++row;
    const std::size_t next = row + std::size_t(by);
    if (next >= rows.size()) { // past the first row or the last: another line of those entered
      if (on_older) on_older(by);
    } else {
      const std::size_t in = count(std::string_view(*_text).substr(rows[row].first, _caret - rows[row].first));
      move(on_from(*_text, rows[next].first, in, rows[next].second), shift);
    }
    break;
  }
  case Key::Backspace: case Key::Delete: {
    const bool back = s.key == Key::Backspace;
    const Undo::State was = state();
    if (_caret == _anchor)
      _anchor = back ? (ctrl ? word(*_text, _caret, false) : before(*_text, _caret)) : (ctrl ? word(*_text, _caret, true) : after(*_text, _caret));
    if (_caret != _anchor) _undo.before(was, was.caret == was.anchor && !ctrl ? Undo::By::Erasing : Undo::By::Whole), erase_chosen(), _undo.after(_caret), changed();
    break;
  }
  case Key::A:
    if (ctrl) _anchor = 0, _caret = _text->size();
    break;
  case Key::X: case Key::C:
    if (!ctrl || s.again) break;
    if (from == to) return false; // what is chosen above, then
    ui()->copy(_text->substr(from, to - from));
    if (s.key == Key::X) _undo.before(state(), Undo::By::Whole), erase_chosen(), _undo.after(_caret), changed();
    break;
  default: break;
  }
  return !ctrl; // a key of an alias's, perhaps
}

std::size_t LineEditor::at(Vector2 where) const {
  const auto rows = broken(*_text, across(box().width));
  const std::size_t shown = std::min<std::size_t>(rows.size(), 8);
  const auto row = std::size_t(std::clamp((where.y - box().y) / tall(), 0.0, double(shown - 1))) + rows.size() - shown;
  return nearest(*_text, rows[row].first, rows[row].second, where.x - box().x, *font(mono), size_now());
}
void LineEditor::on_press(Vector2 where) { move(at(where), false); }
void LineEditor::on_drag(Vector2 where) { move(at(where), true); }

void LineEditor::draw(Graphics& g) {
  const auto fixed = g.font(mono);
  const double size = size_now(), w = letter(), h = tall();
  const auto rows = broken(*_text, across(box().width));
  const auto [a, b] = std::minmax({std::min(_caret, _text->size()), std::min(_anchor, _text->size())});
  // The last rows, when there are more than it shows: the caret is mostly there.
  for (std::size_t i = rows.size() > 8 ? rows.size() - 8 : 0, y = 0; i < rows.size(); ++i, ++y) {
    const auto [from, to] = rows[i];
    const Vector2 corner{box().x, box().y + double(y) * h};
    const auto x_of = [&, from = from](std::size_t at) { return corner.x + font(mono)->width(std::string_view(*_text).substr(from, at - from), size); };
    if (a < b && a <= to && b > from)
      g.fill_rectangle({x_of(std::max(a, from)), corner.y, x_of(std::min(b, to)) - x_of(std::max(a, from)) + (b > to ? w / 2 : 0), h}, look().picked);
    g.draw_text(std::string_view(*_text).substr(from, to - from), corner, size, theme().text);
    const bool last = i + 1 == rows.size();
    if (_caret < from || !(_caret < to || last || _caret < rows[i + 1].first)) continue;
    _drawn = {x_of(std::min(_caret, to)), corner.y, 2, h};
    if (focused() && !elsewhere && (asleep || std::fmod(_blink, 1.0) < 0.55)) g.fill_rectangle(_drawn, theme().accent);
  }
}

// ---- the scrollback ----

Scrollback::Scrollback() {
  size(fill(), fill());
  on_click([this] {
    if (!hands || !clicked_only()) return;
    const Said* said = nullptr;
    const Thing* one = thing_at(_pressed, &said);
    if (!one || one != thing_at(ui()->mouse())) return;
    _to = _from; // nothing is chosen by it
    hands->click(*one, said->things, said->who);
  });
  on_context([this](Vector2 at) {
    const Said* said = nullptr;
    const Thing* one = hands ? thing_at(at, &said) : nullptr;
    std::vector<MenuRow> rows = one ? hands->menu(*one, said->things, said->who) : std::vector<MenuRow>{};
    if (const std::string words = chosen(); !words.empty()) rows.push_back({.words = "Copy what you chose", .act = [this, words] { ui()->copy(words); }});
    if (!rows.empty()) Hands::open(*ui(), std::move(rows), at);
  });
}

bool Scrollback::clicked_only() const { return _from == _to || (ui()->mouse() - _pressed).length() <= may_slip * theme().text_size / 16; } // larger letters, a larger way

template <class F> void Scrollback::each_thing(F what) const {
  if (!hands || _rows.empty()) return;
  const std::size_t from = top(), rows = std::min(_rows.size() - std::min(_rows.size(), from), in_view());
  const double w = letter(), h = tall(), size = theme().text_size, left = box().x + w * double(_who);
  double y = first_y();
  for (std::size_t i = from; i < from + rows; ++i, y += h) {
    const Row& r = _rows[i];
    const Said& s = _all[r.said];
    for (const Thing& t : s.things) {
      const std::size_t a = std::max(t.at, r.from), b = std::min(t.at + t.size, r.to);
      if (a >= b) continue;
      const auto x_of = [&](std::size_t at) { return left + w * double(r.in) + font(mono)->width(std::string_view(s.words).substr(r.from, at - r.from), size); };
      if (!what(s, t, Rectangle{x_of(a), y, x_of(b) - x_of(a), h})) return;
    }
  }
}

const Thing* Scrollback::thing_at(Vector2 where, const Said** in, Rectangle* at) const {
  const Thing* out = nullptr;
  each_thing([&](const Said& s, const Thing& t, const Rectangle& b) {
    if (!b.contains(where)) return true;
    out = &t;
    if (in) *in = &s;
    if (at) *at = b;
    return false;
  });
  return out;
}

std::vector<std::pair<Thing, Vector2>> Scrollback::spots() const {
  std::vector<std::pair<Thing, Vector2>> out;
  const Thing* last = nullptr;
  each_thing([&](const Said&, const Thing& t, const Rectangle& b) {
    if (&t != last) out.emplace_back(t, Vector2{b.x + b.width / 2, b.y + b.height / 2});
    return last = &t, true;
  });
  return out;
}

std::vector<Takeable> Scrollback::takeable() const {
  std::vector<Takeable> out;
  const Thing* last = nullptr;
  each_thing([&](const Said& s, const Thing& t, const Rectangle& b) {
    if (&t != last) out.push_back({t, s.who, {}, b});
    return last = &t, true;
  });
  std::ranges::reverse(out);
  return out;
}

void Scrollback::look_for_things() {
  if (!hands || _rows.empty()) return;
  // Only of what is seen: thousands of things may have been said, and looking takes a moment for each.
  const std::size_t from = top(), rows = std::min(_rows.size() - std::min(_rows.size(), from), in_view());
  for (std::size_t i = from; i < from + rows; ++i)
    if (Said& s = _all[_rows[i].said]; s.looked != hands->news) s.looked = hands->news, s.things = hands->find(s.words, s.by == Said::By::Person);
}

void Scrollback::update(double) {
  look_for_things();
  if (!hands || !hovered() || ui()->held()) return;
  const Said* said = nullptr;
  Rectangle at;
  const Thing* one = thing_at(ui()->mouse(), &said, &at);
  if (one) each_thing([&](const Said&, const Thing& t, const Rectangle& b) { return &t != one || (at = around(at, b), true); }); // all the rows that it is in
  hands->at(one, said ? said->things : std::vector<Thing>{}, said ? said->who : "", at);
}

void Scrollback::say(Said said) {
  ready_letters(said.words);
  if (const std::size_t wants = std::clamp<std::size_t>(count(said.who) + 2, 10, 20); wants > _who) _who = wants, _laid = 0;
  if (_all.size() == most) {
    _all.pop_front();
    _laid = 0; // every row is one said earlier now
  }
  _all.push_back(std::move(said));
  lay_rows();
}
void Scrollback::clear() { _all.clear(), _rows.clear(), _laid = _up = 0, _who = 10, _from = _to = {}; }
void Scrollback::page(int by) {
  const std::size_t much = std::max<std::size_t>(1, in_view() - 1), most_up = _rows.size() > in_view() ? _rows.size() - in_view() : 0;
  _up = by < 0 ? std::min(most_up, _up + much) : _up - std::min(_up, much);
}
std::string Scrollback::words() const {
  std::string out;
  for (const Said& s : _all) out += (s.who.empty() ? "" : s.who + ": ") + s.words + "\n";
  return out;
}

void Scrollback::lay_rows() {
  const auto across = std::size_t(std::max(20.0, box().width / letter() - double(_who) - 1));
  if (across != _across) _across = across, _laid = 0;
  if (_laid == 0) _rows.clear();
  const std::size_t was = _rows.size();
  for (; _laid < _all.size(); ++_laid) {
    bool first = true;
    const Said& s = _all[_laid];
    // Lists are WeaverOS's own; what somebody else wrote is broken as it is.
    if (s.by == Said::By::Terminal || s.by == Said::By::Session)
      for (const auto& [from, to, in] : hung(s.words, _across)) _rows.push_back({_laid, from, to, in, std::exchange(first, false)});
    else
      for (const auto& [from, to] : broken(s.words, _across)) _rows.push_back({_laid, from, to, 0, std::exchange(first, false)});
  }
  if (_up > 0 && was > 0 && _rows.size() > was) _up += _rows.size() - was; // what is being read stays where it is
}

Scrollback::Place Scrollback::at(Vector2 where) const {
  if (_rows.empty()) return {};
  const auto row = std::min(_rows.size() - 1, top() + std::size_t(std::max(0.0, (where.y - first_y()) / tall())));
  const Row& r = _rows[row];
  const double x = where.x - box().x - letter() * double(_who + r.in);
  return {row, nearest(_all[r.said].words, r.from, r.to, x, *font(mono), theme().text_size)};
}
void Scrollback::on_press(Vector2 where) { _from = _to = at(where), _pressed = where; }
void Scrollback::on_drag(Vector2 where) { _to = at(where); }
bool Scrollback::on_wheel(Vector2 by) {
  if (ctrl && on_larger) return on_larger(by.y > 0 ? 1 : by.y < 0 ? -1 : 0), true;
  const double rows = by.y * 3;
  const std::size_t most_up = _rows.size() > in_view() ? _rows.size() - in_view() : 0;
  _up = std::size_t(std::clamp(double(_up) + rows, 0.0, double(most_up)));
  return true;
}
bool Scrollback::on_keys(const Input&) { return false; }

std::string Scrollback::chosen() const {
  const auto [a, b] = std::minmax(_from, _to);
  std::string out;
  for (std::size_t i = a.row; i <= b.row && i < _rows.size() && a != b; ++i) {
    const Row& r = _rows[i];
    const std::size_t from = i == a.row ? a.at : r.from, to = i == b.row ? b.at : r.to;
    // A line that was only broken to fit is one line still.
    if (i > a.row && (r.first || r.from != _rows[i - 1].to)) out += '\n';
    if (to > from) out += _all[r.said].words.substr(from, to - from);
  }
  return out;
}

void Scrollback::draw(Graphics& g) {
  lay_rows();
  const auto only = g.clipped(box());
  const auto fixed = g.font(mono);
  const Theme& t = theme();
  const double w = letter(), h = tall(), size = t.text_size, left = box().x + w * double(_who);
  const auto [a, b] = std::minmax(_from, _to);
  const std::size_t from = top(), rows = std::min(_rows.size() - std::min(_rows.size(), from), in_view());
  // Few enough for the window: they stand on the line, and not up at the top.
  double y = first_y();
  each_thing([&](const Said& s, const Thing& one, const Rectangle& b) { return hands->draw(g, t, b, hands->is_at(one, s.who)), true; });
  for (std::size_t i = from; i < from + rows; ++i, y += h) {
    const Row& r = _rows[i];
    const Said& s = _all[r.said];
    const std::string_view words = std::string_view(s.words).substr(r.from, r.to - r.from);
    const Color c = s.by == Said::By::Trouble ? t.danger : s.by == Said::By::Terminal ? t.faint : t.text;
    if (a != b && i >= a.row && i <= b.row) {
      const std::size_t first = i == a.row ? a.at : r.from, last = i == b.row ? b.at : r.to;
      const auto x_of = [&](std::size_t at) { return left + w * double(r.in) + font(mono)->width(std::string_view(s.words).substr(r.from, at - r.from), size); };
      g.fill_rectangle({x_of(first), y, std::max(3.0, x_of(last) - x_of(first)), h}, look().picked);
    }
    // What another said has a bar beside it, all the way down, that no words can draw.
    if (s.by == Said::By::Other || s.by == Said::By::Session) g.fill_rectangle({left - w * 0.9, y, 2, h}, s.by == Said::By::Other ? look().theirs : t.line);
    if (r.first && !s.who.empty()) {
      std::string who = s.who;
      if (count(who) > _who - 2) who = who.substr(0, on_from(who, 0, _who - 3, who.size())) + "\xe2\x80\xa6";
      g.draw_text(who, {left - w * (1.5 + double(count(who))), y}, size, s.by == Said::By::Person ? t.accent : t.faint);
    }
    const auto letters = g.font(s.by == Said::By::Person ? "machine:monospace bold" : mono); // what one typed oneself is looked for the most
    g.draw_text(words, {left + w * double(r.in), y}, size, c);
  }
  if (_up > 0) g.draw_text(std::format("{} more below", _up == 1 ? "1 row" : std::to_string(_up) + " rows"), {left, box().bottom() - h}, size, t.accent);
}

} // namespace terminal
