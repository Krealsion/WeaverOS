#include "bar_view.hpp"
#include "look.hpp"
#include "title.hpp"

#include <zengine/ui/interface.hpp>

#include <algorithm>
#include <cmath>

namespace terminal {

using namespace zen;

namespace {
constexpr const char *mono = "machine:monospace", *bold = "machine:monospace bold";
double letters_of(const std::string& s) { return double(std::ranges::count_if(s, [](char c) { return (std::uint8_t(c) & 0xC0) != 0x80; })); }
/// So many letters of it, with a sign when that is not all.
std::string first_of(const std::string& s, double most) {
  if (letters_of(s) <= most) return s;
  std::string out;
  for (std::size_t i = 0, n = 0; i < s.size(); ++i) {
    if ((std::uint8_t(s[i]) & 0xC0) != 0x80 && double(++n) > most - 1) break;
    out += s[i];
  }
  return out + "\xe2\x80\xa6";
}
} // namespace

BarItem::BarItem(OpenThing thing, std::string mark, std::function<bool()> in_front) : _t(std::move(thing)), _mark(std::move(mark)), _in_front(std::move(in_front)) {
  on_click([this] {
    const OpenThing t = _t; // the bar may be another once it is done
    if (_on_wheel) return t.settings();
    press(t, _was_front);
  });
  if (_t.settings) tooltip(Words(std::function<std::string()>([this] { return ui() && wheel().contains(ui()->mouse()) ? "What can be set of " + _t.name : std::string(); })));
}
Rectangle BarItem::wheel() const {
  if (!_t.settings || !(hovered() || held())) return {};
  const double wide = std::round(theme().text_size * 1.7);
  return {box().right() - wide, box().y, wide, box().height};
}
std::string BarItem::words() const { return (_mark.empty() ? "" : "[" + _mark + "] ") + _t.name + (_t.count.empty() ? "" : " " + _t.count) + (_t.down ? ", minimised" : _t.front ? ", in front" : ""); }

double BarItem::fit_width(double widest) {
  const double w = font(mono)->advance(U'0', theme().text_size);
  return std::min(widest, std::ceil(w * (letters_of(_mark) + letters_of(_t.name) + (_t.count.empty() ? 0 : letters_of(_t.count) + 1) + (_mark.empty() ? 0 : 1) + 5)));
}
double BarItem::fit_height(double) { return std::round(font(mono)->line_height(theme().text_size) * 1.55); }
void BarItem::update(double dt) { _warm = std::clamp(_warm + (hovered() ? dt : -dt) * 8, 0.0, 1.0); }
void BarItem::draw(Graphics& g) {
  const Theme& t = theme();
  const double size = t.text_size, w = font(mono)->advance(U'0', size), row = font(mono)->line_height(size), y = box().y + std::round((box().height - row) / 2);
  const Color ground = _t.front ? look().chosen : t.panel;
  g.fill_rectangle(box(), (held() ? look().field : ground).mixed(look().hover, held() ? 0 : _warm), t.rounded * 0.7);
  if (_t.front) g.fill_rectangle({box().x + t.rounded, box().bottom() - 2, box().width - t.rounded * 2, 2}, t.accent);
  // What it is: a place lies in the window, a window stands by itself, an application is filled. Hollow and faint when it is down.
  const double s = std::round(size * 0.6), x0 = std::round(box().x + w * 1.1), y0 = std::round(box().center().y - s / 2);
  const Color ink = _t.down ? t.faint : t.text;
  if (_t.kind == OpenThing::Kind::Application) _t.down ? g.draw_rectangle({x0, y0, s, s}, ink, 1.4, s / 2) : g.fill_circle({x0 + s / 2, y0 + s / 2}, s / 2, ink);
  else {
    g.draw_rectangle({x0, y0, s, s}, ink, 1.4, 1);
    if (_t.kind == OpenThing::Kind::Window) g.fill_rectangle({x0, y0, s, std::max(2.0, std::round(s * 0.3))}, ink);
    else g.fill_rectangle({x0, y0 + s - std::max(2.0, std::round(s * 0.3)), s, std::max(2.0, std::round(s * 0.3))}, ink);
  }
  double x = x0 + s + w;
  if (!_mark.empty()) {
    const auto fixed = g.font(mono);
    g.draw_text(_mark, {x, y}, size, t.faint), x += w * (letters_of(_mark) + 1);
  }
  const Rectangle set = wheel();
  if (set.width > 0) {
    const bool over = ui() && set.contains(ui()->mouse());
    draw_wheel(g, {std::round(set.center().x), std::round(set.center().y)}, std::round(size * 0.66), std::max(1.0, size / 11), over ? t.text : t.faint, ground.mixed(look().hover, _warm));
  }
  const double room = (box().right() - set.width - x) / w - (set.width > 0 ? 0 : 1) - (_t.count.empty() ? 0 : letters_of(_t.count) + 1);
  const std::string name = first_of(_t.name, std::max(3.0, room));
  {
    const auto fixed = g.font(_t.down ? mono : bold);
    g.draw_text(name, {x, y}, size, _t.down && _warm == 0 ? t.faint : t.text), x += w * (letters_of(name) + 1);
  }
  if (_t.count.empty()) return;
  const auto fixed = g.font(mono);
  g.draw_text(_t.count, {x, y}, size, _t.loud ? look().ask : t.faint);
}

BarPlus::BarPlus(std::string key, std::function<bool()> on) : _on(std::move(on)) {
  tooltip(Words(std::function<std::string()>([this, key] { return _on() ? "Done" + key : "Another place: Decisions, Agents, Letters, Status, Live" + key; })));
}
double BarPlus::fit_width(double) { return std::round(theme().text_size * 2.4); }
double BarPlus::fit_height(double) { return std::round(font(mono)->line_height(theme().text_size) * 1.55); }
void BarPlus::update(double dt) { _warm = std::clamp(_warm + (hovered() ? dt : -dt) * 8, 0.0, 1.0); }
void BarPlus::draw(Graphics& g) {
  const Theme& t = theme();
  g.fill_rectangle(box(), (_on() ? look().chosen : t.panel).mixed(look().hover, _warm), t.rounded * 0.7);
  const double s = std::round(t.text_size * 0.7), thick = std::max(1.0, t.text_size / 10);
  const Vector2 c{std::round(box().center().x), std::round(box().center().y)};
  const Color ink = t.faint.mixed(t.text, _warm);
  const double a = s / 2 * (_on() ? 0.7071 : 0); // turned by an eighth it closes
  if (_on()) g.draw_line({c.x - a, c.y - a}, {c.x + a, c.y + a}, ink, thick), g.draw_line({c.x + a, c.y - a}, {c.x - a, c.y + a}, ink, thick);
  else g.draw_line({c.x - s / 2, c.y}, {c.x + s / 2, c.y}, ink, thick), g.draw_line({c.x, c.y - s / 2}, {c.x, c.y + s / 2}, ink, thick);
}

} // namespace terminal
