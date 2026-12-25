#include "windows.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <sstream>

namespace terminal {

using zen::Rectangle;

namespace {
constexpr double least_wide = 260, least_tall = 160; ///< at 100 %
bool digits(const std::string& s) { return !s.empty() && s.size() < 5 && std::ranges::all_of(s, [](char c) { return c >= '0' && c <= '9'; }); }
bool two(const std::string& s, double* a, double* b) {
  const std::size_t comma = s.find(',');
  if (comma == std::string::npos) return false;
  char *end = nullptr, *also = nullptr;
  const std::string x = s.substr(0, comma), y = s.substr(comma + 1);
  const double one = std::strtod(x.c_str(), &end), other = std::strtod(y.c_str(), &also);
  if (x.empty() || y.empty() || *end || *also || !std::isfinite(one) || !std::isfinite(other)) return false;
  return *a = one, *b = other, true;
}
std::string number(double v) {
  std::string s = std::format("{:.2f}", v);
  while (s.back() == '0') s.pop_back();
  if (s.back() == '.') s.pop_back();
  return s == "-0" ? "0" : s;
}
/// A monitor's name as one word of plain letters.
std::string one_word(const std::string& s) {
  std::string out;
  for (const char c : s) out += std::isalnum(std::uint8_t(c)) || c == '-' || c == '_' || c == '.' ? c : '-';
  return out.substr(0, 60);
}
} // namespace

std::string take_windows(const std::string& text, const std::string& name, std::vector<WindowRow>* rows, std::vector<std::string>* troubles) {
  std::string rest;
  std::stringstream all(text);
  int n = 0;
  for (std::string line; std::getline(all, line);) {
    ++n;
    std::stringstream parts(line);
    std::string word, of;
    if (line.empty() || line[0] == ' ' || line[0] == '\t' || !(parts >> word) || small(word) != "window") {
      rest += line + "\n";
      continue;
    }
    rest += "#\n"; // so that what is wrong in the others is said by the row it stands in
    const auto wrong = [&](const std::string& why) {
      if (troubles) troubles->push_back(std::format("{}, row {}: {}", name, n, why));
    };
    WindowRow r;
    parts >> of;
    if (!digits(of) || (r.number = std::atoi(of.c_str())) < 2 || r.number > 99) {
      wrong("a window has a number from 2 on, as the first is the one with your line: `window 2 screen=1`");
      continue;
    }
    if (std::ranges::any_of(*rows, [&](const WindowRow& o) { return o.number == r.number; })) {
      wrong("there is a window " + of + " already");
      continue;
    }
    for (std::string part; parts >> part;) {
      const std::size_t eq = part.find('=');
      const std::string what = small(part.substr(0, eq)), is = eq == std::string::npos ? "" : part.substr(eq + 1);
      if (what == "screen" && digits(is) && std::atoi(is.c_str()) >= 1) r.screen = std::atoi(is.c_str());
      else if (what == "monitor" && !is.empty()) r.monitor = one_word(is);
      else if (what == "at" && two(is, &r.x, &r.y)) {}
      else if (what == "size" && two(is, &r.w, &r.h)) {}
      else if (what == "full" && (small(is) == "yes" || small(is) == "no")) r.full = small(is) == "yes";
      else if (what == "letters" && digits(is) && std::atoi(is.c_str()) >= 6 && std::atoi(is.c_str()) <= 72) r.letters = std::atoi(is.c_str());
      else wrong("`" + harmless(part) + "` is not understood: a window has screen=2, at=10,5, size=60,80, full=yes or no, and letters=20");
    }
    r.x = std::clamp(r.x, 0.0, 99.0), r.y = std::clamp(r.y, 0.0, 99.0), r.w = std::clamp(r.w, 1.0, 100.0), r.h = std::clamp(r.h, 1.0, 100.0);
    rows->push_back(std::move(r));
  }
  return rest;
}
std::string windows_text(const std::vector<WindowRow>& rows) {
  std::string out;
  for (const WindowRow& r : rows) {
    out += std::format("window {}  screen={}  at={},{}  size={},{}  full={}", r.number, r.screen, number(r.x), number(r.y), number(r.w), number(r.h), r.full ? "yes" : "no");
    if (r.letters) out += std::format("  letters={}", r.letters);
    if (!r.monitor.empty()) out += "  monitor=" + one_word(r.monitor);
    out += "\n";
  }
  return out;
}

int screen_of(const WindowRow& row, const std::vector<ScreenIs>& screens) {
  if (!row.monitor.empty()) {
    const auto is = std::ranges::find_if(screens, [&](const ScreenIs& s) { return one_word(s.monitor) == row.monitor; });
    if (is != screens.end()) return int(is - screens.begin());
    // Where the system has no names for them now, the number is all there is.
    if (std::ranges::any_of(screens, [](const ScreenIs& s) { return !s.monitor.empty(); })) return -1;
  }
  return row.screen >= 1 && std::size_t(row.screen) <= screens.size() ? row.screen - 1 : -1;
}

Rectangle box_of(const WindowRow& row, const ScreenIs& screen) {
  if (row.full) return screen.all;
  const Rectangle& in = screen.room;
  Rectangle out{0, 0, std::min(in.width, std::max(least_wide * screen.scale, std::round(in.width * row.w / 100))), std::min(in.height, std::max(least_tall * screen.scale, std::round(in.height * row.h / 100)))};
  out.x = in.x + std::clamp(std::round(in.width * row.x / 100), 0.0, in.width - out.width);
  out.y = in.y + std::clamp(std::round(in.height * row.y / 100), 0.0, in.height - out.height);
  return out;
}
int screen_with(const Rectangle& box, const std::vector<ScreenIs>& screens) {
  int best = -1;
  double most = 0, nearest = 1e18;
  for (std::size_t i = 0; i < screens.size(); ++i) {
    const Rectangle& s = screens[i].all;
    const double wide = std::min(box.right(), s.right()) - std::max(box.x, s.x), tall = std::min(box.bottom(), s.bottom()) - std::max(box.y, s.y);
    const double shared = wide > 0 && tall > 0 ? wide * tall : 0;
    const double dx = box.center().x - s.center().x, dy = box.center().y - s.center().y, far = dx * dx + dy * dy;
    if (shared > most || (most <= 0 && shared <= 0 && far < nearest)) best = int(i), most = std::max(most, shared), nearest = far;
  }
  return best;
}
void moved_to(WindowRow& row, const Rectangle& box, const std::vector<ScreenIs>& screens) {
  const int n = screen_with(box, screens);
  if (n < 0) return;
  const ScreenIs& s = screens[std::size_t(n)];
  row.screen = n + 1, row.monitor = one_word(s.monitor);
  if (row.full || s.room.width <= 0 || s.room.height <= 0) return; // it keeps the place that it goes back to
  const auto part = [](double at, double from, double of) { return std::clamp(std::round((at - from) / of * 10000) / 100, 0.0, 100.0); };
  row.x = part(box.x, s.room.x, s.room.width), row.y = part(box.y, s.room.y, s.room.height);
  row.w = std::max(1.0, part(box.width, 0, s.room.width)), row.h = std::max(1.0, part(box.height, 0, s.room.height));
}
Rectangle at_rest(const Rectangle& hand, std::optional<Moves> moves_x, std::optional<Moves> moves_y, const std::vector<ScreenIs>& screens, const std::vector<Rectangle>& others, double reach) {
  std::vector<Stop> across, down;
  // An edge counts only where the window comes past it: one far above or beside is no line that anybody sees.
  const auto near_x = [&](const Rectangle& r) { return hand.y < r.bottom() + reach && r.y < hand.bottom() + reach; };
  const auto near_y = [&](const Rectangle& r) { return hand.x < r.right() + reach && r.x < hand.right() + reach; };
  const auto add = [&](const Rectangle& r, const char* what) {
    if (near_x(r)) across.push_back({r.x, what}), across.push_back({r.right(), what});
    if (near_y(r)) down.push_back({r.y, what}), down.push_back({r.bottom(), what});
  };
  for (const Rectangle& o : others) add(o, "another window");
  for (const ScreenIs& s : screens) {
    add(s.room, "the screen"), add(s.all, "the screen");
    if (near_x(s.room)) across.push_back({s.room.center().x, "half"});
    if (near_y(s.room)) down.push_back({s.room.center().y, "half"});
  }
  Rectangle out = hand;
  if (moves_x) {
    const Rests r = come_to_rest(hand.x, hand.width, *moves_x, across, reach);
    out.x = r.at, out.width = r.size;
  }
  if (moves_y) {
    const Rests r = come_to_rest(hand.y, hand.height, *moves_y, down, reach);
    out.y = r.at, out.height = r.size;
  }
  return out;
}
int free_number(const std::vector<WindowRow>& rows) {
  int n = 2;
  while (std::ranges::any_of(rows, [&](const WindowRow& r) { return r.number == n; })) ++n;
  return n;
}

} // namespace terminal
