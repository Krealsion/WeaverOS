#include "made_of.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace terminal {

using namespace zen;

namespace {
int number(const Color& c) { return c.red << 16 | c.green << 8 | c.blue; }

/// Two of the look's between which this one lies, and which of them is the nearer: that one first.
struct Between {
  std::string near, far;
};
std::optional<Between> between(const Color& c, const std::vector<std::pair<std::string, Color>>& all) {
  std::optional<Between> out;
  double least = 1.6; // steps of a screen: what a mix is rounded by
  for (std::size_t i = 0; i < all.size(); ++i)
    for (std::size_t j = i + 1; j < all.size(); ++j) {
      const Color &a = all[i].second, &b = all[j].second;
      const double d[] = {double(b.red) - a.red, double(b.green) - a.green, double(b.blue) - a.blue}, w[] = {double(c.red) - a.red, double(c.green) - a.green, double(c.blue) - a.blue};
      const double long_ = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
      if (long_ < 200) continue; // these two are nearly one
      const double t = (d[0] * w[0] + d[1] * w[1] + d[2] * w[2]) / long_;
      if (t < 0.02 || t > 0.98) continue;
      double off = 0;
      for (int k = 0; k < 3; ++k) off = std::max(off, std::abs(w[k] - t * d[k]));
      if (off < least) least = off, out = t < 0.5 ? Between{all[i].first, all[j].first} : Between{all[j].first, all[i].first};
    }
  return out;
}
} // namespace

std::vector<Seen> seen_in(const std::vector<Mark>& all, const Look& look, const Rectangle& room, int* behind) {
  std::vector<std::pair<std::string, Color>> names;
  std::map<int, std::string> called;
  for (const LookName& n : look_names())
    if (const auto c = worn(look, n.name)) names.emplace_back(n.name, *c), called.emplace(number(*c), n.name);
  // A mixed colour is made of what is there as well, before it is of anything else: some of the look's are nearly one.
  std::vector<std::pair<std::string, Color>> there;
  for (const Mark& m : all)
    if (const auto is = called.find(number(m.color)); m.color.alpha && is != called.end() && !std::ranges::contains(there, is->second, &std::pair<std::string, Color>::first) && m.covers().common(room).height > 0) there.emplace_back(is->second, m.color);
  std::map<int, std::optional<Between>> mixed;
  std::vector<Seen> out;
  if (behind) *behind = 0;
  for (const Mark& m : all) {
    if (m.color.alpha == 0 || m.kind == Mark::Kind::Image || m.kind == Mark::Kind::Pattern || m.kind == Mark::Kind::Shade) continue;
    Rectangle at = m.covers();
    if (!m.points.empty()) { // a line or a shape has no box
      Vector2 low = m.place(m.points.front()), high = low;
      for (const Vector2 p : m.points) {
        const Vector2 q = m.place(p);
        low = {std::min(low.x, q.x), std::min(low.y, q.y)}, high = {std::max(high.x, q.x), std::max(high.y, q.y)};
      }
      at = {low.x - m.thickness / 2, low.y - m.thickness / 2, high.x - low.x + m.thickness, high.y - low.y + m.thickness};
    }
    if (m.clip) at = at.common(*m.clip);
    at = at.common(room);
    if (at.width < 0.5 || at.height < 0.5) continue;
    if (const auto is = called.find(number(m.color)); is != called.end()) {
      out.push_back({is->second, "", at, m.kind == Mark::Kind::Text});
      continue;
    }
    const auto [known, fresh] = mixed.try_emplace(number(m.color));
    if (fresh && !(known->second = between(m.color, there))) known->second = between(m.color, names);
    if (known->second) out.push_back({known->second->near, known->second->far, at, m.kind == Mark::Kind::Text});
    else if (behind) ++*behind;
  }
  return out;
}

std::vector<Made> made_of(const std::vector<Seen>& all) {
  std::vector<Made> out;
  for (const bool pure : {true, false})
    for (const LookName& n : look_names())
      for (const Seen& s : all) {
        if (s.name != n.name || s.meets.empty() != pure) continue;
        auto is = std::ranges::find_if(out, [&](const Made& m) { return m.name == s.name && m.meets == s.meets; });
        if (is == out.end()) is = out.insert(out.end(), {s.name, s.meets, {}});
        // Beside one that is there already, as the words of a row are.
        const auto beside = std::ranges::find_if(is->at, [&](const Rectangle& r) {
          const double high = std::min(r.bottom(), s.at.bottom()) - std::max(r.y, s.at.y), gap = std::max(r.x, s.at.x) - std::min(r.right(), s.at.right());
          return s.letters && high > 0.6 * std::min(r.height, s.at.height) && std::abs(r.height - s.at.height) < 3 && gap < 1.2 * s.at.height;
        });
        if (beside == is->at.end()) is->at.push_back(s.at);
        else {
          const double x = std::min(beside->x, s.at.x), y = std::min(beside->y, s.at.y);
          *beside = {x, y, std::max(beside->right(), s.at.right()) - x, std::max(beside->bottom(), s.at.bottom()) - y};
        }
      }
  return out;
}

const Seen* seen_at(const std::vector<Seen>& all, Vector2 at) {
  for (auto s = all.rbegin(); s != all.rend(); ++s)
    if (s->at.contains(at)) return &*s;
  return nullptr;
}

} // namespace terminal
