#include "sheet.hpp"

#include <zengine/font.hpp>
#include <zengine/ui/theme.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace ask {

using zen::Color;
using zen::Rectangle;
using zen::Vector2;

namespace {
constexpr double edge = 20, gap = 8, title_size = 13, instruction_size = 19, content_size = 14, big_size = 16, small_size = 12.5, remark_size = 13;
const zen::Font& font() { return *zen::Font::basic(); }
double height(const std::string& words, double size, double width) { return font().measure(words, size, width).y; }
} // namespace

Sheet::Sheet(Question q) : _q(std::move(q)) {
  for (const Choice& c : _q.choices) {
    const std::size_t line = std::min(c.words.find('\n'), c.words.size());
    _boxes.push_back({c.id, {}, c.words.substr(0, line), line < c.words.size() ? c.words.substr(line + 1) : "", c.allows});
  }
  _boxes.push_back({cancel, {}, _q.cancel, _q.later, false});
  _focus = _boxes.size() - 1;
}

double Sheet::said(double width) const {
  const double w = width - 2 * edge;
  return height(_q.title, title_size, w) + gap + height(_q.instruction, instruction_size, w) + gap + height(_q.content, content_size, w);
}

double Sheet::below(double width) const {
  double all = 2 * gap;
  for (const Box& b : _boxes) all += gap + 16 + font().line_height(big_size) + (_small_too && !b.small.empty() ? height(b.small, small_size, width - 2 * edge - 28) : 0);
  if (!_remark.empty()) all += gap + height(_remark, remark_size, width - 2 * edge);
  return all + edge - gap;
}

double Sheet::wants(double width) const {
  Sheet whole = *this;
  whole._small_too = true;
  return edge + whole.said(width) + whole.below(width);
}

void Sheet::arrange(Vector2 size) {
  _size = size;
  _small_too = true;
  // The buttons are always there, whole. The words above them give way: they are moved, and the end has to be seen.
  constexpr double least = 90;
  if (size.y - below(size.x) - edge < least) _small_too = false;
  double y = std::max(edge, size.y - below(size.x));
  _words = {edge, edge, size.x - 2 * edge, std::max(0.0, y - edge)};
  if (!_remark.empty()) y += gap + height(_remark, remark_size, size.x - 2 * edge);
  y += 2 * gap;
  for (Box& b : _boxes) {
    const double h = 16 + font().line_height(big_size) + (_small_too && !b.small.empty() ? height(b.small, small_size, size.x - 2 * edge - 28) : 0);
    b.where = {edge, y, size.x - 2 * edge, h};
    y += h + gap;
  }
  _all = said(size.x);
  scroll(0);
}

void Sheet::scroll(double by) {
  const double last = std::max(0.0, _all - _words.height);
  _at = std::clamp(_at + by, 0.0, last);
}

void Sheet::shown(double now) {
  if (ready(now) && _words.height > 0 && _at >= _all - _words.height - 1) _seen_whole = true;
}

bool Sheet::may(int id) const {
  const auto b = std::ranges::find_if(_boxes, [&](const Box& each) { return each.id == id; });
  return b != _boxes.end() && (!b->allows || _seen_whole);
}

void Sheet::choose(std::size_t i) {
  if (may(_boxes[i].id)) _chosen = _boxes[i].id;
}

void Sheet::key(Key k, bool again, double now) {
  if (!hears_keys(now)) return _keys_from = std::max(_keys_from, now + still), void(); // they are typing, and not to this
  const std::size_t n = _boxes.size();
  switch (k) {
  case Key::Next: case Key::Down: _focus = (_focus + 1) % n; break;
  case Key::Before: case Key::Up: _focus = (_focus + n - 1) % n; break;
  case Key::PageDown: scroll(_words.height * 0.8); break;
  case Key::PageUp: scroll(-_words.height * 0.8); break;
  case Key::Escape: if (!again) _chosen = cancel; break;
  case Key::Press: if (!again) choose(_focus); break;
  case Key::Other: break;
  }
}

void Sheet::button(bool down, Vector2 at, double now) {
  _mouse = at;
  std::size_t on = none;
  for (std::size_t i = 0; i < _boxes.size(); ++i)
    if (_boxes[i].where.contains(at)) on = i;
  if (down) {
    _held = ready(now) ? on : none; // one that went down before is let go for nothing
    if (_held != none) _focus = _held;
  } else if (const std::size_t was = std::exchange(_held, none); was != none && was == on) {
    choose(on);
  }
}

void Sheet::wheel(double by, double now) {
  if (ready(now)) scroll(-by * 40);
}

void Sheet::draw(zen::Graphics& g, double now) const {
  const zen::Theme t;
  const bool is_ready = ready(now);
  const Color accent = _q.loud ? zen::colors::white : t.accent, on_accent = _q.loud ? Color::hex(0x8f1420) : t.on_accent;
  g.clear(_q.loud ? Color::hex(0x8f1420) : t.panel);
  {
    const auto within = g.clipped(_words);
    double y = _words.y - _at;
    const auto say = [&](const std::string& words, double size, Color color) {
      for (const std::string_view line : font().lines(words, size, _words.width)) {
        if (y > _words.y - 40 && y < _words.y + _words.height) g.draw_text(line, {_words.x, y}, size, color);
        y += font().line_height(size);
      }
      y += gap;
    };
    say(_q.title, title_size, accent);
    say(_q.instruction, instruction_size, zen::colors::white);
    say(_q.content, content_size, _q.loud ? zen::colors::white : t.text);
  }
  if (const double last = _all - _words.height; last > 1) {
    const double h = std::max(24.0, _words.height * _words.height / _all), y = _words.y + (_words.height - h) * _at / last;
    g.fill_rectangle({_size.x - 9, y, 4, h}, accent, 2);
    if (!_seen_whole) {
      const Rectangle bar{0, _words.y + _words.height - 22, _size.x, 22};
      g.fill_rectangle(bar, accent);
      g.draw_text("There is more: Page Down. Until you have seen it, nothing is allowed", bar, 13, on_accent);
    }
  }
  if (!_remark.empty()) {
    double y = _words.y + _words.height + gap;
    for (const std::string_view line : font().lines(_remark, remark_size, _size.x - 2 * edge)) g.draw_text(line, {edge, y}, remark_size, Color::hex(0xffb4b4)), y += font().line_height(remark_size);
  }
  for (std::size_t i = 0; i < _boxes.size(); ++i) {
    const Box& b = _boxes[i];
    const bool can = is_ready && may(b.id), under = can && b.where.contains(_mouse);
    const auto faint = g.faded(can ? 1 : 0.45);
    g.fill_rectangle(b.where, i == _held && under ? t.line : under ? t.raised.lighter(0.08) : t.raised, 6);
    if (i == _focus) g.draw_rectangle(b.where, accent, 2, 6);
    g.draw_text(b.big, {b.where.x + 14, b.where.y + 8}, big_size, t.text);
    double y = b.where.y + 8 + font().line_height(big_size);
    if (_small_too)
      for (const std::string_view line : font().lines(b.small, small_size, b.where.width - 28)) g.draw_text(line, {b.where.x + 14, y}, small_size, t.faint), y += font().line_height(small_size);
  }
}

} // namespace ask
