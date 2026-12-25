#include "hands_view.hpp"

#include <zengine/ui/interface.hpp>

#include <cmath>

namespace terminal {

using namespace zen;

Cursor Hands::pointer() const { return ui() ? ui()->cursor() : Cursor::Arrow; }

void Hands::draw(Graphics& g) {
  const Theme& t = theme();
  if (const Rectangle& l = seen.line; l.width > 0 && l.height > 0) { // brighter where it can be taken, and bright while it is
    const double thick = seen.held ? 3 : 2;
    const Color c = seen.held ? t.accent : t.accent.faded(0.75);
    if (l.width > l.height) g.fill_rectangle({l.x, std::round(l.center().y - thick / 2), l.width, thick}, c);
    else g.fill_rectangle({std::round(l.center().x - thick / 2), l.y, thick, l.height}, c);
  }
}

} // namespace terminal
