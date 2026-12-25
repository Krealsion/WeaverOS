#include "hands_view.hpp"
#include "look.hpp"

#include <zengine/ui/interface.hpp>

#include <cmath>

namespace terminal {

using namespace zen;

Cursor Hands::pointer() const { return ui() ? ui()->cursor() : Cursor::Arrow; }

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

void Hands::draw(Graphics& g) {
  const Theme& t = theme();
  if (seen.rest.width > 0 && seen.rest.height > 0) g.fill_rectangle(seen.rest, amber(t));
  if (const Rectangle& l = seen.line; l.width > 0 && l.height > 0) { // brighter where it can be taken, and bright while it is
    const double thick = seen.held ? 3 : 2;
    const Color c = seen.held ? t.accent : t.accent.faded(0.75);
    if (l.width > l.height) g.fill_rectangle({l.x, std::round(l.center().y - thick / 2), l.width, thick}, c);
    else g.fill_rectangle({std::round(l.center().x - thick / 2), l.y, thick, l.height}, c);
  }
  if (!seen.says.empty() && ui()) tag(g, t, seen.says, ui()->mouse(), box(), letter(), row());
}

} // namespace terminal
