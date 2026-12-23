#include "editor.hpp"

#include <zengine/font.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <cmath>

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

std::vector<std::pair<std::size_t, std::size_t>> broken(const std::string& text, std::size_t letters) {
  std::vector<std::pair<std::size_t, std::size_t>> out;
  std::size_t from = 0;
  while (true) {
    const std::size_t end = std::min(text.find('\n', from), text.size());
    while (count(std::string_view(text).substr(from, end - from)) > letters) {
      std::size_t cut = on_from(text, from, letters, end);
      // Between words where there is a place, so that a word is not cut when it need not be.
      const std::size_t gap = text.rfind(' ', cut);
      if (gap != std::string::npos && gap > from && gap + 1 < end && cut - gap < letters / 2) cut = gap + 1;
      out.emplace_back(from, cut);
      from = cut;
    }
    out.emplace_back(from, end);
    if (end == text.size()) return out;
    from = end + 1;
  }
}

// ---- the line ----

void LineEditor::set(std::string words) {
  *_text = std::move(words);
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
  erase_chosen();
  _text->insert(_caret, in);
  _caret = _anchor = _caret + in.size();
  changed();
}
void LineEditor::move(std::size_t to, bool choosing) {
  _caret = to, _blink = 0;
  if (!choosing) _anchor = to;
}

bool LineEditor::on_keys(const Input& input) {
  const bool shift = input.shift(), ctrl = input.ctrl() && !input.alt();
  _caret = std::min(_caret, _text->size()), _anchor = std::min(_anchor, _text->size());
  const auto [from, to] = std::minmax(_caret, _anchor);
  // `pressed` and never `repeated`: a key held down enters nothing.
  if (input.pressed(Key::Enter) || input.pressed(Key::PadEnter)) {
    if (shift) type("\n");
    else if (!ctrl && on_enter) on_enter();
    return !ctrl; // Ctrl+Enter is the window's
  }
  if (input.pressed(Key::Tab)) return on_tab ? on_tab(), true : true;
  if (input.pressed(Key::Escape) || input.pressed(Key::PageUp) || input.pressed(Key::PageDown)) return false;
  if (input.repeated(Key::Left)) move(from != to && !shift ? from : ctrl ? word(*_text, _caret, false) : before(*_text, _caret), shift);
  if (input.repeated(Key::Right)) move(from != to && !shift ? to : ctrl ? word(*_text, _caret, true) : after(*_text, _caret), shift);
  if (input.pressed(Key::Home)) move(0, shift);
  if (input.pressed(Key::End)) move(_text->size(), shift);
  for (const auto& [key, by] : {std::pair{Key::Up, -1}, {Key::Down, 1}}) {
    if (!input.repeated(key)) continue;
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
  }
  const bool back = input.repeated(Key::Backspace), ahead = input.repeated(Key::Delete);
  if (back || ahead) {
    if (_caret == _anchor)
      _anchor = back ? (ctrl ? word(*_text, _caret, false) : before(*_text, _caret)) : (ctrl ? word(*_text, _caret, true) : after(*_text, _caret));
    if (_caret != _anchor) erase_chosen(), changed();
  }
  if (ctrl) {
    if (input.pressed(Key::A)) _anchor = 0, _caret = _text->size();
    const bool cut = input.pressed(Key::X);
    if ((input.pressed(Key::C) || cut) && _caret != _anchor) {
      const auto [a, b] = std::minmax(_caret, _anchor);
      ui()->copy(_text->substr(a, b - a));
      if (cut) erase_chosen(), changed();
    } else if (input.pressed(Key::C)) return false; // what is chosen above, then
  }
  if (!input.typed().empty()) type(input.typed());
  if (!input.pasted().empty()) type(input.pasted());
  return !ctrl; // a key of an alias's, perhaps
}

std::size_t LineEditor::at(Vector2 where) const {
  const auto rows = broken(*_text, across(box().width));
  const std::size_t shown = std::min<std::size_t>(rows.size(), 8);
  const auto row = std::size_t(std::clamp((where.y - box().y) / tall(), 0.0, double(shown - 1))) + rows.size() - shown;
  return on_from(*_text, rows[row].first, std::size_t(std::max(0.0, std::round((where.x - box().x) / letter()))), rows[row].second);
}
void LineEditor::on_press(Vector2 where) { move(at(where), false); }
void LineEditor::on_drag(Vector2 where) { move(at(where), true); }

void LineEditor::draw(Graphics& g) {
  const auto fixed = g.font(mono);
  const double size = size_now(), w = letter(), h = tall();
  const auto rows = broken(*_text, across(box().width));
  const auto [a, b] = std::minmax(std::min(_caret, _text->size()), std::min(_anchor, _text->size()));
  // The last rows, when there are more than it shows: the caret is mostly there.
  for (std::size_t i = rows.size() > 8 ? rows.size() - 8 : 0, y = 0; i < rows.size(); ++i, ++y) {
    const auto [from, to] = rows[i];
    const Vector2 corner{box().x, box().y + double(y) * h};
    const auto x_of = [&](std::size_t at) { return corner.x + w * double(count(std::string_view(*_text).substr(from, at - from))); };
    if (a < b && a <= to && b > from)
      g.fill_rectangle({x_of(std::max(a, from)), corner.y, x_of(std::min(b, to)) - x_of(std::max(a, from)) + (b > to ? w / 2 : 0), h}, theme().accent.faded(0.35));
    g.draw_text(std::string_view(*_text).substr(from, to - from), corner, size, theme().text);
    const bool last = i + 1 == rows.size();
    if (focused() && std::fmod(_blink, 1.0) < 0.55 && _caret >= from && (_caret < to || last || _caret < rows[i + 1].first))
      g.fill_rectangle({x_of(std::min(_caret, to)), corner.y, 2, h}, theme().accent);
  }
}

// ---- the scrollback ----

void Scrollback::say(Said said) {
  if (_all.size() == most) {
    _all.pop_front();
    _laid = 0; // every row is one said earlier now
  }
  _all.push_back(std::move(said));
  lay_rows();
}
void Scrollback::clear() { _all.clear(), _rows.clear(), _laid = _up = 0, _from = _to = {}; }
void Scrollback::page(int by) {
  const std::size_t much = std::max<std::size_t>(1, in_view() - 1), most_up = _rows.size() > in_view() ? _rows.size() - in_view() : 0;
  _up = by < 0 ? std::min(most_up, _up + much) : _up - std::min(_up, much);
}
std::string Scrollback::words() const {
  std::string out;
  for (const Said& s : _all) out += (s.who.empty() ? "" : s.who + ": ") + s.words + "\n";
  return out;
}

constexpr std::size_t who_room = 10; // letters kept for who said it

void Scrollback::lay_rows() {
  const auto across = std::size_t(std::max(20.0, box().width / letter() - double(who_room) - 1));
  if (across != _across) _across = across, _laid = 0;
  if (_laid == 0) _rows.clear();
  const std::size_t was = _rows.size();
  for (; _laid < _all.size(); ++_laid) {
    bool first = true;
    for (const auto& [from, to] : broken(_all[_laid].words, _across)) _rows.push_back({_laid, from, to, std::exchange(first, false)});
  }
  if (_up > 0 && was > 0 && _rows.size() > was) _up += _rows.size() - was; // what is being read stays where it is
}

Scrollback::Place Scrollback::at(Vector2 where) const {
  if (_rows.empty()) return {};
  const auto row = std::min(_rows.size() - 1, top() + std::size_t(std::max(0.0, (where.y - box().y) / tall())));
  const Row& r = _rows[row];
  const double x = (where.x - box().x) / letter() - double(who_room);
  return {row, on_from(_all[r.said].words, r.from, std::size_t(std::max(0.0, std::round(x))), r.to)};
}
void Scrollback::on_press(Vector2 where) { _from = _to = at(where); }
void Scrollback::on_drag(Vector2 where) { _to = at(where); }
bool Scrollback::on_wheel(Vector2 by) {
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
  const double w = letter(), h = tall(), size = t.text_size, left = box().x + w * double(who_room);
  const auto [a, b] = std::minmax(_from, _to);
  const std::size_t from = top(), rows = std::min(_rows.size() - std::min(_rows.size(), from), in_view());
  // Few enough for the window: they stand on the line, and not up at the top.
  double y = box().bottom() - double(rows) * h;
  for (std::size_t i = from; i < from + rows; ++i, y += h) {
    const Row& r = _rows[i];
    const Said& s = _all[r.said];
    const std::string_view words = std::string_view(s.words).substr(r.from, r.to - r.from);
    const Color c = s.by == Said::By::Trouble ? t.danger : s.by == Said::By::Terminal ? t.faint : t.text;
    if (a != b && i >= a.row && i <= b.row) {
      const std::size_t first = i == a.row ? a.at : r.from, last = i == b.row ? b.at : r.to;
      const auto x_of = [&](std::size_t at) { return left + w * double(count(std::string_view(s.words).substr(r.from, at - r.from))); };
      g.fill_rectangle({x_of(first), y, std::max(3.0, x_of(last) - x_of(first)), h}, t.accent.faded(0.35));
    }
    // What another said has a bar beside it, all the way down, that no words can draw.
    if (s.by == Said::By::Other || s.by == Said::By::Session) g.fill_rectangle({left - w * 0.9, y, 2, h}, s.by == Said::By::Other ? t.accent : t.line);
    if (r.first && !s.who.empty()) {
      std::string who = s.who;
      if (count(who) > who_room - 2) who = who.substr(0, on_from(who, 0, who_room - 3, who.size())) + "~";
      g.draw_text(who, {left - w * (1.5 + double(count(who))), y}, size, s.by == Said::By::Person ? t.accent : t.faint);
    }
    g.draw_text(words, {left, y}, size, c);
  }
  if (_up > 0) g.draw_text("more below", {box().right() - w * 11, box().bottom() - h}, size, t.accent);
}

} // namespace terminal
