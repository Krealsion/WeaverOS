#include "palette_view.hpp"
#include "hands_view.hpp"
#include "look.hpp"

#include <cmath>

namespace terminal {

using namespace zen;

namespace {
constexpr const char* mono = "machine:monospace";
double so_wide(const std::string& s, const Font& f, double size) { return f.width(s, size); }
} // namespace

void Palette::draw_over(Graphics& g) { g.fill_rectangle(Grasp::ends, theme().ground); }

ColourRow::ColourRow(Color color, std::string says, std::string behind, bool chosen, std::function<void()> take) : _color(color), _says(std::move(says)), _behind(std::move(behind)), _chosen(chosen) { on_click(std::move(take)); }
double ColourRow::fit_width(double most) { return std::min(most, std::ceil(terminal::so_wide(_says + "  " + _behind, *font(mono), theme().text_size) + theme().text_size * 3)); }
double ColourRow::fit_height(double) { return std::round(font(mono)->line_height(theme().text_size) * 1.5); }
void ColourRow::draw(Graphics& g) {
  const Theme& t = theme();
  if (_chosen || lit) g.fill_rectangle(box(), _chosen ? look().chosen : look().hover, 4);
  const double s = std::round(t.text_size * 0.95), y = std::round(box().center().y - s / 2), x = box().x + std::round(t.text_size * 0.5);
  g.fill_rectangle({x, y, s, s}, _color, 3), g.draw_rectangle({x, y, s, s}, look().rim, 1, 3);
  const auto fixed = g.font(mono);
  const double row = std::round(box().y + (box().height - font(mono)->line_height(t.text_size)) / 2);
  g.draw_text(_says, {x + s + std::round(t.text_size * 0.7), row}, t.text_size, t.text);
  if (!_behind.empty()) g.draw_text(_behind, {box().right() - t.text_size * 0.5, row}, t.text_size, t.faint, Align::End);
}

Choice::Choice(std::string says, std::function<bool()> on, std::function<void()> take) : Text([says, on] { return (on() ? "\xe2\x97\x89 " : "\xe2\x97\x8b ") + says; }), _on(on) {
  font(mono).color([this, on] { return on() ? theme().text : theme().faint; }).on_click(std::move(take));
}

} // namespace terminal
