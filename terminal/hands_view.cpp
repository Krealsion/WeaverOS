#include "hands_view.hpp"
#include "look.hpp"

#include <zengine/ui/interface.hpp>

#include <cmath>

namespace terminal {

using namespace zen;

Cursor Grasp::pointer() const { return ui() ? ui()->cursor() : Cursor::Arrow; }

namespace {
/// A few words beside the mouse, on a ground of their own, and inside the window.
void tag(Graphics& g, const Theme& t, const std::string& words, Vector2 mouse, const Rectangle& room, double letter, double row) {
  const double w = letter * double(words.size()) + letter * 2, h = std::round(row * 1.5);
  const Rectangle b{std::round(std::min(mouse.x + letter * 2, room.right() - w - 4)), std::round(mouse.y + h * 1.2 + h > room.bottom() ? mouse.y - h * 1.6 : mouse.y + h * 1.2), w, h};
  g.fill_shadow(b, colors::black.faded(0.4), 10, 5);
  g.fill_rectangle(b, t.raised, 5), g.draw_rectangle(b, t.accent, 1, 5);
  const auto fixed = g.font("machine:monospace");
  g.draw_text(words, {b.x + letter, b.y + std::round((h - row) / 2)}, t.text_size, t.text);
}
} // namespace

double Chip::fit_width(double) { return std::ceil(font("machine:monospace")->width(_what, theme().text_size) + theme().text_size * 1.4); }
double Chip::fit_height(double) { return std::round(font("machine:monospace")->line_height(theme().text_size) * 1.45); }
void Chip::draw(Graphics& g) {
  const Theme& t = theme();
  g.fill_rectangle(box(), hovered() ? look().hover : t.raised, t.rounded * 0.6), g.draw_rectangle(box(), amber(t).faded(0.7), 1, t.rounded * 0.6);
  const auto fixed = g.font("machine:monospace");
  g.draw_text(_what, {box().x + t.text_size * 0.7, box().y + std::round(font("machine:monospace")->line_height(t.text_size) * 0.22)}, t.text_size, t.text);
}

void Swatch::draw(Graphics& g) {
  g.fill_rectangle(box(), _color, 4);
  g.draw_rectangle(box(), _now || hovered() ? theme().text : look().rim, _now ? 2 : 1, 4);
}

namespace {
/// That room without these: what is left of it, in rectangles.
std::vector<Rectangle> without(const Rectangle& room, const std::vector<Rectangle>& these) {
  std::vector<Rectangle> left{room};
  for (const Rectangle& h : these) {
    std::vector<Rectangle> next;
    for (const Rectangle& r : left) {
      const Rectangle c = r.common(h);
      if (c.width <= 0 || c.height <= 0) {
        next.push_back(r);
        continue;
      }
      for (const Rectangle& part : {Rectangle{r.x, r.y, r.width, c.y - r.y}, {r.x, c.bottom(), r.width, r.bottom() - c.bottom()}, {r.x, c.y, c.x - r.x, c.height}, {c.right(), c.y, r.right() - c.right(), c.height}})
        if (part.width > 0.5 && part.height > 0.5) next.push_back(part);
    }
    left = std::move(next);
    if (left.size() > 2000) break;
  }
  return left;
}
/// A rim that goes round, in short strokes.
void light(Graphics& g, const Rectangle& b, double from, const Color& c) {
  constexpr double stroke = 7, gap = 5;
  const double all = 2 * (b.width + b.height);
  const auto spot = [&](double at) {
    if (at < b.width) return Vector2{b.x + at, b.y};
    if ((at -= b.width) < b.height) return Vector2{b.right(), b.y + at};
    if ((at -= b.height) < b.width) return Vector2{b.right() - at, b.bottom()};
    return Vector2{b.x, b.bottom() - (at - b.width)};
  };
  const double corners[] = {b.width, b.width + b.height, 2 * b.width + b.height, all};
  for (double at = std::fmod(from, stroke + gap) - stroke; at < all; at += stroke + gap) {
    double a = std::max(0.0, at);
    const double end = std::min(all, at + stroke);
    for (const double corner : corners)
      if (a < corner && a < end) g.draw_line(spot(a), spot(std::min(end, corner - 0.001)), c, 2), a = corner;
  }
}
} // namespace

void Grasp::draw(Graphics& g) {
  const Theme& t = theme();
  g.fill_rectangle(begins, t.ground); // where nobody sees it
  if (seen.editing) { // one always sees which of the two it is, by the frame and by a word at the top
    g.draw_rectangle(seen.frame, amber(t), 2, 6);
    for (const Seen::Spot& s : seen.spots) {
      if (!s.chosen && !seen.plain && s.title < s.box.height) g.fill_rectangle({s.box.x, s.box.y + s.title, s.box.width, s.box.height - s.title}, (look().parted ? t.panel : t.ground).faded(0.35));
      g.draw_rectangle(s.box.grown(s.chosen ? 4 : 3), s.chosen ? amber(t) : look().rim, s.chosen ? 2 : 1, 5);
      if (s.name.empty()) continue;
      const auto bold = g.font("machine:monospace bold");
      const double w = letter() * double(s.name.size() + 2);
      const Rectangle b{std::max(s.box.x, s.box.right() - w - 4), s.box.y + 4, w, std::round(row() * 1.4)};
      g.fill_rectangle(b, t.raised, 4);
      g.draw_text(s.name, {b.x + letter(), b.y + std::round(row() * 0.2)}, t.text_size, t.text);
    }
    for (const Rectangle& k : seen.knobs) g.fill_rectangle(k, t.faint.mixed(t.ground, 0.2), 3);
    if (const Rectangle& l = seen.chosen_line; l.width > 0) g.draw_rectangle(l.grown(1), amber(t), 2, 4);
  }
  if (!seen.lit.empty()) {
    std::vector<Rectangle> these;
    for (const Rectangle& r : seen.lit) these.push_back(r.grown(3).common(seen.lit_in.grown(3)));
    for (const Rectangle& r : without(seen.lit_in, these)) g.fill_rectangle(r, t.ground.faded(0.25));
    for (const Rectangle& r : these) light(g, r, seen.goes_round, amber(t));
  }
  if (seen.from.width > 0) g.fill_rectangle(seen.from, t.ground.faded(0.6), 4), g.draw_rectangle(seen.from, look().rim, 1, 4);
  for (std::size_t i = 0; i < seen.goes.size(); ++i) {
    g.fill_rectangle(seen.goes[i], t.accent.faded(i ? 0.10 : 0.22), 4);
    g.draw_rectangle(seen.goes[i], t.accent.faded(i ? 0.6 : 1), i ? 1 : 2, 4);
  }
  for (const Rectangle& l : seen.along) // what goes along, fainter than the one under the mouse
    if (!(l == seen.line)) {
      if (l.width > l.height) g.fill_rectangle({l.x, std::round(l.center().y - 1), l.width, 2}, t.accent.faded(0.6));
      else g.fill_rectangle({std::round(l.center().x - 1), l.y, 2, l.height}, t.accent.faded(0.6));
    }
  if (seen.rest.width > 0 && seen.rest.height > 0) g.fill_rectangle(seen.rest, amber(t));
  if (const Rectangle& l = seen.line; l.width > 0 && l.height > 0) { // brighter where it can be taken, and bright while it is
    const double thick = seen.held ? 3 : 2;
    const Color c = seen.held ? t.accent : t.accent.faded(0.75);
    if (l.width > l.height) g.fill_rectangle({l.x, std::round(l.center().y - thick / 2), l.width, thick}, c);
    else g.fill_rectangle({std::round(l.center().x - thick / 2), l.y, thick, l.height}, c);
  }
  for (const Seen::Joint& j : seen.joints) {
    const double r = std::round(row() * 0.36);
    if (!(j.a == j.b)) g.draw_line(j.a, j.b, amber(t).faded(0.6), 2);
    for (const Vector2 at : {j.a, j.b}) {
      g.fill_circle(at, r, amber(t)), g.fill_circle(at, r * 0.5, t.ground);
      if (j.a == j.b) break;
    }
  }
  if (!seen.says.empty() && ui()) tag(g, t, seen.says, ui()->mouse(), box(), letter(), row());
}

} // namespace terminal
