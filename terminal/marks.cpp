#include "marks.hpp"
#include "look.hpp"

#include <zengine/font.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace terminal {

using namespace zen;

namespace {
constexpr std::string_view home = "asdfghjkl";
}

std::vector<std::string> marks_for(std::size_t many) {
  many = std::min(many, home.size() * home.size());
  // As many as may be have one letter; each of the others begins with one that none has alone.
  const std::size_t alone = many <= home.size() ? many : (home.size() * home.size() - many) / (home.size() - 1);
  std::vector<std::string> out;
  for (std::size_t i = 0; i < alone; ++i) out.emplace_back(1, home[i]);
  for (std::size_t i = alone; i < home.size() && out.size() < many; ++i)
    for (std::size_t k = 0; k < home.size() && out.size() < many; ++k) out.push_back({home[i], home[k]});
  return out;
}

void Marks::draw(Graphics& g) {
  const Theme& t = theme();
  const auto fixed = g.font("machine:monospace bold");
  const auto f = font("machine:monospace bold");
  const double size = t.text_size, w = f->advance(U'0', size), high = f->line_height(size);
  const Color fill = look().ask, ink = fill.brightness() > 0.62 ? Color::hex(0x14161c) : colors::white;
  for (const One& m : all) {
    if (!m.name.starts_with(typed)) continue;
    const std::string rest = m.name.substr(typed.size());
    const double wide = w * (double(rest.size()) + 0.7);
    // Beside the first of its words, so that these can be read still; of a row, where it begins.
    const double x = std::max(1.0, m.row ? m.at.x - wide * 0.35 : m.at.x - wide - 1), y = m.at.y + std::round((std::min(m.at.height, high * 1.4) - high) / 2);
    g.fill_rectangle({x, y, wide, high}, fill, 3);
    g.draw_text(rest, {x + w * 0.35, y}, size, ink);
  }
}

} // namespace terminal
