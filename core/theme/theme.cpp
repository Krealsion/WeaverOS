#include "theme.hpp"
#include "colour.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <set>
#include <sstream>

namespace living::theme {

namespace {

// A theme is words from anybody: it is read whole or not, and in no time.
constexpr std::size_t most_text = 64 * 1024, most_line = 500, most_names = 500, most_deep = 32;
constexpr double most_number = 1e6;

std::string trim(std::string_view s) {
  std::size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return std::string(s.substr(a, b - a));
}

/// A line without its comment: `#` and a space, or `#` at its end. `#` before anything else is a
/// colour.
std::string without_comment(std::string_view line) {
  const std::string t = trim(line);
  if (!t.empty() && t[0] == '#') return "";
  bool quoted = false;
  for (std::size_t i = 0; i < line.size(); ++i) {
    if (line[i] == '"') quoted = !quoted;
    if (quoted || line[i] != '#') continue;
    if (i + 1 == line.size() || std::isspace(static_cast<unsigned char>(line[i + 1])))
      return trim(line.substr(0, i));
  }
  return trim(line);
}

std::optional<double> number_of(std::string_view s) {
  if (s.empty()) return std::nullopt;
  double v = 0;
  const char* end = s.data() + s.size();
  const auto r = std::from_chars(s.data() + (s[0] == '+' ? 1 : 0), end, v);
  if (r.ec != std::errc() || r.ptr != end || !(std::abs(v) <= most_number)) return std::nullopt; // nor "inf" and "nan", which are read as well
  return v;
}

/// The words of a value: a quoted part, a call with its parentheses, or a run without spaces.
std::vector<std::string> tokens(std::string_view s) {
  std::vector<std::string> out;
  std::size_t i = 0;
  while (i < s.size()) {
    if (std::isspace(static_cast<unsigned char>(s[i]))) {
      ++i;
      continue;
    }
    std::size_t j = i;
    if (s[i] == '"') {
      j = s.find('"', i + 1);
      j = j == std::string_view::npos ? s.size() : j + 1;
    } else {
      int depth = 0;
      while (j < s.size() && (depth > 0 || !std::isspace(static_cast<unsigned char>(s[j])))) {
        if (s[j] == '(') ++depth;
        if (s[j] == ')') --depth;
        ++j;
      }
    }
    out.emplace_back(s.substr(i, j - i));
    i = j;
  }
  return out;
}

double decode(double v) { // sRGB's curve, taken off
  const double a = std::abs(v);
  const double l = a <= 0.04045 ? a / 12.92 : std::pow((a + 0.055) / 1.055, 2.4);
  return v < 0 ? -l : l;
}
double encode(double v) { // and put on
  const double a = std::abs(v);
  const double e = a <= 0.0031308 ? a * 12.92 : 1.055 * std::pow(a, 1 / 2.4) - 0.055;
  return v < 0 ? -e : e;
}

Colour from_encoded(double r, double g, double b, double a) { return {decode(r), decode(g), decode(b), a}; }

std::optional<Colour> hex_colour(std::string_view s, std::string& why) {
  if (s.empty() || s[0] != '#') return std::nullopt;
  const std::string_view h = s.substr(1);
  for (char c : h)
    if (!std::isxdigit(static_cast<unsigned char>(c))) return why = "`" + std::string(s) + "` is not a colour", std::nullopt;
  const auto part = [&](std::size_t at, std::size_t n) {
    unsigned v = 0;
    std::from_chars(h.data() + at, h.data() + at + n, v, 16);
    return n == 1 ? v * 17 : v;
  };
  if (h.size() == 3 || h.size() == 4) {
    const std::size_t n = 1;
    return from_encoded(part(0, n) / 255.0, part(1, n) / 255.0, part(2, n) / 255.0,
                        h.size() == 4 ? part(3, n) / 255.0 : 1);
  }
  if (h.size() == 6 || h.size() == 8)
    return from_encoded(part(0, 2) / 255.0, part(2, 2) / 255.0, part(4, 2) / 255.0,
                        h.size() == 8 ? part(6, 2) / 255.0 : 1);
  why = "`" + std::string(s) + "` is not a colour: #rgb, #rrggbb or #rrggbbaa";
  return std::nullopt;
}

/// The parts of a call: `rgb(1 2 3 / 0.5)` is "rgb" and {1, 2, 3} and 0.5.
struct Call {
  std::string name;
  std::vector<std::string> parts;
  std::optional<std::string> alpha;
};

std::optional<Call> call_of(std::string_view s) {
  const auto open = s.find('(');
  if (open == std::string_view::npos || s.back() != ')') return std::nullopt;
  Call c;
  c.name = Theme::key(s.substr(0, open));
  std::string inside(s.substr(open + 1, s.size() - open - 2));
  const auto slash = inside.find('/');
  if (slash != std::string::npos) c.alpha = trim(inside.substr(slash + 1)), inside.resize(slash);
  std::replace(inside.begin(), inside.end(), ',', ' ');
  std::istringstream in(inside);
  for (std::string p; in >> p;) c.parts.push_back(p);
  return c;
}

/// A part of a call as a number: `50%` is half of `whole`.
std::optional<double> part_of(const std::string& p, double whole) {
  if (!p.empty() && p.back() == '%') {
    const auto v = number_of(std::string_view(p).substr(0, p.size() - 1));
    if (!v) return std::nullopt;
    return *v / 100 * whole;
  }
  return number_of(p);
}

namespace cs = living::colour;

/// An angle: a number of degrees, or with `deg`, `turn` or `rad` after it.
std::optional<double> angle_of(const std::string& p) {
  const auto ends = [&](std::string_view w) { return p.size() > w.size() && p.ends_with(w); };
  const auto head = [&](std::size_t n) { return number_of(std::string_view(p).substr(0, p.size() - n)); };
  if (ends("deg")) return head(3);
  if (ends("turn")) {
    const auto v = head(4);
    return v ? std::optional<double>(*v * 360) : std::nullopt;
  }
  if (ends("rad")) {
    const auto v = head(3);
    return v ? std::optional<double>(*v * 180 / 3.14159265358979323846) : std::nullopt;
  }
  if (p == "none") return 0.0;
  return number_of(p);
}

Colour of_space(const cs::Three& v, cs::Space s, double a) {
  const cs::Three l = cs::convert(v, s, cs::Space::srgb_linear);
  return {l[0], l[1], l[2], a};
}
cs::Three linear_of(const Colour& c) { return {c.r, c.g, c.b}; }

/// A colour from a call: rgb(), hsl(), hwb(), hsv(), lab(), lch(), oklab(), oklch(), color(),
/// cmyk(), kelvin(). Its parts as CSS Color 4 reads them; a percentage is of each part's own whole.
std::optional<Colour> call_colour(const Call& c, std::string& why) {
  std::vector<std::string> parts = c.parts;
  std::optional<std::string> alpha = c.alpha;
  const auto bad = [&](const std::string& p) { return why = "`" + p + "` is not a number, in " + c.name + "()", std::nullopt; };
  const auto alpha_of = [&](double& a) {
    a = 1;
    if (!alpha) return true;
    const auto x = part_of(*alpha, 1);
    if (!x) return false;
    a = std::clamp(*x, 0.0, 1.0);
    return true;
  };
  // Each part: `whole` is what 100% is; `hue` reads an angle.
  struct Part {
    double whole;
    bool hue = false;
  };
  const auto read = [&](std::initializer_list<Part> want, cs::Three& out) -> bool {
    if (parts.size() != want.size()) {
      why = c.name + "() takes " + std::to_string(want.size()) + " parts, and an alpha after `/`";
      return false;
    }
    std::size_t i = 0;
    for (const Part& w : want) {
      const std::string& p = parts[i];
      const auto x = p == "none" ? std::optional<double>(0) : w.hue ? angle_of(p) : part_of(p, w.whole);
      if (!x) return bad(p), false;
      out[i++] = *x;
    }
    return true;
  };
  const std::string& n = c.name;
  if ((n == "rgba" || n == "hsla") && !alpha && parts.size() == 4) alpha = parts.back(), parts.pop_back();
  cs::Three v{};
  double a = 1;
  if (n == "rgb" || n == "rgba") {
    if (!alpha && parts.size() == 4) alpha = parts.back(), parts.pop_back();
    if (!read({{255}, {255}, {255}}, v)) return std::nullopt;
    if (!alpha_of(a)) return bad(*alpha);
    return of_space({v[0] / 255, v[1] / 255, v[2] / 255}, cs::Space::srgb, a);
  }
  if (n == "hsl" || n == "hsla" || n == "hwb" || n == "hsv" || n == "hsb") {
    // Saturation, lightness, whiteness, blackness and value as CSS writes them: 0 to 100.
    if (!read({{0, true}, {100}, {100}}, v)) return std::nullopt;
    if (!alpha_of(a)) return bad(*alpha);
    const cs::Space s = n == "hwb" ? cs::Space::hwb : (n == "hsv" || n == "hsb") ? cs::Space::hsv : cs::Space::hsl;
    return of_space({v[0], v[1] / 100, v[2] / 100}, s, a);
  }
  if (n == "lab" || n == "lch" || n == "oklab" || n == "oklch") {
    const bool ok = n.starts_with("ok"), polar = n.ends_with("ch");
    const double l_whole = ok ? 1 : 100;
    const double c_whole = ok ? 0.4 : polar ? 150 : 125;
    if (polar ? !read({{l_whole}, {c_whole}, {0, true}}, v) : !read({{l_whole}, {c_whole}, {c_whole}}, v))
      return std::nullopt;
    if (!alpha_of(a)) return bad(*alpha);
    const cs::Space s = ok ? (polar ? cs::Space::oklch : cs::Space::oklab) : (polar ? cs::Space::lch : cs::Space::lab);
    return of_space(v, s, a);
  }
  if (n == "color") {
    if (parts.empty()) return why = "color() names a space first: color(display-p3 1 0 0)", std::nullopt;
    const auto space = cs::space_named(parts[0]);
    if (!space) return why = "no colour space `" + parts[0] + "`", std::nullopt;
    parts.erase(parts.begin());
    if (cs::has_hue(*space)) return why = "color() takes RGB or XYZ spaces; " + parts[0] + "() is written on its own", std::nullopt;
    if (!read({{1}, {1}, {1}}, v)) return std::nullopt;
    if (!alpha_of(a)) return bad(*alpha);
    return of_space(v, *space, a);
  }
  if (n == "cmyk") {
    if (parts.size() != 4) return why = "cmyk() takes four parts: cyan, magenta, yellow and black", std::nullopt;
    std::array<double, 4> k{};
    for (std::size_t i = 0; i < 4; ++i) {
      const auto x = part_of(parts[i], 1);
      if (!x) return bad(parts[i]);
      k[i] = std::clamp(*x, 0.0, 1.0);
    }
    if (!alpha_of(a)) return bad(*alpha);
    return of_space(cs::srgb_of_cmyk(k), cs::Space::srgb, a);
  }
  if (n == "kelvin") {
    if (parts.size() != 1) return why = "kelvin() takes one part: a temperature, 1667 to 25000", std::nullopt;
    const auto t = number_of(parts[0]);
    if (!t) return bad(parts[0]);
    if (!alpha_of(a)) return bad(*alpha);
    // The white of that light, as bright as sRGB can show it.
    cs::Three l = cs::convert(cs::white_at(*t), cs::Space::xyz_d65, cs::Space::srgb_linear);
    const double most = std::max({l[0], l[1], l[2]});
    for (auto& x : l) x /= most;
    return of_space(l, cs::Space::srgb_linear, a);
  }
  why = "no colour is written `" + c.name + "(...)`";
  return std::nullopt;
}

/// Part of the way from one colour to another. Without a space, as the screen is sent them, as
/// zen::Color::mixed does, so a mixed colour looks the same here; in a space, there, a hue the
/// shorter way round.
Colour mixed(const Colour& a, const Colour& b, double t, std::optional<cs::Space> in = std::nullopt) {
  t = std::clamp(t, 0.0, 1.0);
  const double alpha = a.a + (b.a - a.a) * t;
  if (!in) {
    const auto part = [t](double x, double y) { return decode(encode(x) + (encode(y) - encode(x)) * t); };
    return {part(a.r, b.r), part(a.g, b.g), part(a.b, b.b), alpha};
  }
  cs::Three x = cs::convert(linear_of(a), cs::Space::srgb_linear, *in);
  cs::Three y = cs::convert(linear_of(b), cs::Space::srgb_linear, *in);
  cs::Three m;
  for (std::size_t i = 0; i < 3; ++i) m[i] = x[i] + (y[i] - x[i]) * t;
  if (cs::has_hue(*in)) {
    const std::size_t h = (*in == cs::Space::lch || *in == cs::Space::oklch) ? 2 : 0;
    const std::size_t c = h == 2 ? 1 : 1;
    // A colour without chroma has no hue of its own: it takes the other's.
    if (x[c] < 1e-6) x[h] = y[h];
    if (y[c] < 1e-6) y[h] = x[h];
    double d = y[h] - x[h];
    if (d > 180) d -= 360;
    if (d < -180) d += 360;
    m[h] = x[h] + d * t;
  }
  return of_space(m, *in, alpha);
}

/// OKLCH's lightness, chroma or hue of a colour, set or turned.
Colour in_oklch(const Colour& c, int part, double value, bool turned = false) {
  cs::Three v = cs::convert(linear_of(c), cs::Space::srgb_linear, cs::Space::oklch);
  v[std::size_t(part)] = turned ? v[std::size_t(part)] + value : value;
  if (part == 1) v[1] = std::max(0.0, v[1]);
  return of_space(v, cs::Space::oklch, c.a);
}

struct Raw {
  std::string written;
  int line = 0;
  std::string file;
  bool under = false; ///< of the text that counts where the theme says nothing
};

struct Reading {
  std::vector<Problem>* problems;
  const Reader* read;
  std::vector<std::string> order;
  std::map<std::string, std::vector<Raw>, std::less<>> raw; ///< all that was said for a name, the last word last
  std::vector<std::string> files;
  std::string name;

  void problem(const std::string& file, int line, std::string words) {
    if (problems) problems->push_back({file, line, std::move(words)});
  }

  void take(std::string_view text, const std::string& file, int depth, bool under = false) {
    if (!under) files.push_back(file);
    if (text.starts_with("\xef\xbb\xbf")) text.remove_prefix(3);
    if (text.size() > most_text) return problem(file, 0, "it is larger than " + std::to_string(most_text / 1024) + " KB: no theme is, and nothing of it is read");
    int line_number = 0;
    std::size_t at = 0;
    while (at <= text.size()) {
      const std::size_t end = std::min(text.find('\n', at), text.size());
      const std::string_view whole = text.substr(at, end - at);
      at = end + 1;
      ++line_number;
      if (whole.size() > most_line) {
        problem(file, line_number, "the row is longer than " + std::to_string(most_line) + " letters");
        continue;
      }
      const std::string line = without_comment(whole);
      if (line.empty()) continue;
      const auto colon = line.find(':');
      const auto first_space = line.find_first_of(" \t");
      const std::string first = line.substr(0, std::min(first_space, line.size()));
      if ((first == "theme" || first == "display" || first == "from") &&
          (colon == std::string::npos || colon > first_space)) {
        const std::string rest = first_space == std::string::npos ? "" : trim(line.substr(first_space));
        if (first == "theme" || first == "display") {
          if (!under && (depth == 0 || name.empty())) name = rest;
          continue;
        }
        if (rest.empty()) {
          problem(file, line_number, "`from` names no file");
          continue;
        }
        if (depth >= 8 || files.size() >= 16 || under) {
          problem(file, line_number, "`from` goes to more than 8 files one from the other, or to more than 16 in all");
          continue;
        }
        if (std::find(files.begin(), files.end(), rest) != files.end()) {
          problem(file, line_number, "`" + rest + "` is already read: a theme cannot come from itself");
          continue;
        }
        const auto text_of = read && *read ? (*read)(rest) : std::nullopt;
        if (!text_of) {
          problem(file, line_number, "no theme file `" + rest + "`");
          continue;
        }
        take(*text_of, rest, depth + 1);
        continue;
      }
      if (colon == std::string::npos) {
        problem(file, line_number, "a row is `name: value`, `theme <words>` or `from <file>`");
        continue;
      }
      const std::string name_written = trim(line.substr(0, colon));
      const std::string value = trim(line.substr(colon + 1));
      const std::string k = Theme::key(name_written);
      if (k.empty() || !std::all_of(k.begin(), k.end(), [](char c) {
            return std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-';
          })) {
        problem(file, line_number, "`" + name_written + "` is not a name: letters, digits, `.`, `-` and `_`");
        continue;
      }
      if (value.empty()) {
        problem(file, line_number, "`" + name_written + "` says nothing after `:`");
        continue;
      }
      if (!raw.contains(k)) {
        if (order.size() >= most_names) return problem(file, line_number, "a theme has at most " + std::to_string(most_names) + " names: what comes after this row is not read");
        order.push_back(k);
      }
      raw[k].push_back({value, line_number, file, under});
    }
  }
};

struct Working {
  Reading& r;
  std::map<std::string, Value, std::less<>> done;
  std::set<std::string, std::less<>> failed;
  std::vector<std::string> on_the_way;

  std::optional<Value> of_name(const std::string& k, std::string& why) {
    if (const auto d = done.find(k); d != done.end()) return d->second;
    if (failed.contains(k)) return why = "`" + k + "` cannot be read", std::nullopt;
    const auto it = r.raw.find(k);
    if (it == r.raw.end()) return why = "no name `" + k + "` in the theme", std::nullopt;
    if (std::find(on_the_way.begin(), on_the_way.end(), k) != on_the_way.end()) {
      std::string loop;
      for (const auto& n : on_the_way) loop += n + " -> ";
      return why = "names that come from each other: " + loop + k, std::nullopt;
    }
    if (on_the_way.size() >= most_deep) return why = "more than " + std::to_string(most_deep) + " names that come from each other", std::nullopt;
    return resolve(k, &why);
  }

  std::optional<Colour> colour_token(const std::string& t, std::string& why) {
    if (!t.empty() && t[0] == '#') return hex_colour(t, why);
    if (const auto c = call_of(t)) {
      if (c->name == "readable") return readable(*c, why);
      return call_colour(*c, why);
    }
    if (number_of(t)) return why = "`" + t + "` is a number, not a colour", std::nullopt;
    const auto v = of_name(Theme::key(t), why);
    if (!v) return std::nullopt;
    if (v->kind != Value::Kind::Colour) return why = "`" + t + "` is not a colour", std::nullopt;
    return v->colour;
  }

  /// readable(<colour>) is black or white, whichever is read better on it; readable(<colour>, <a>,
  /// <b> ...) the best read of those named. By WCAG 2's contrast.
  std::optional<Colour> readable(const Call& c, std::string& why) {
    if (c.parts.empty()) return why = "readable() names the colour to be read on", std::nullopt;
    const auto ground = colour_token(c.parts[0], why);
    if (!ground) return std::nullopt;
    std::vector<Colour> choices;
    for (std::size_t i = 1; i < c.parts.size(); ++i) {
      const auto x = colour_token(c.parts[i], why);
      if (!x) return std::nullopt;
      choices.push_back(*x);
    }
    if (choices.empty()) choices = {{0, 0, 0, 1}, {1, 1, 1, 1}};
    const Colour* best = &choices[0];
    double most = -1;
    for (const auto& x : choices) {
      const double k = cs::contrast(linear_of(x), cs::Space::srgb_linear, linear_of(*ground), cs::Space::srgb_linear);
      if (k > most) most = k, best = &x;
    }
    return *best;
  }

  std::optional<Value> evaluate(const Raw& raw, std::string& why) {
    Value v;
    v.written = raw.written;
    v.line = raw.line;
    v.file = raw.file;
    const auto t = tokens(raw.written);
    if (t.empty()) return why = "nothing to read", std::nullopt;
    if (t[0][0] == '"') {
      if (t.size() > 1 || t[0].size() < 2 || t[0].back() != '"') return why = "words are one quoted part", std::nullopt;
      v.kind = Value::Kind::Words;
      v.words = t[0].substr(1, t[0].size() - 2);
      return v;
    }
    if (const auto n = number_of(t[0])) {
      if (t.size() > 1) return why = "a number is said alone", std::nullopt;
      v.kind = Value::Kind::Number;
      v.number = *n;
      return v;
    }
    // A name alone may be any kind; with changes after it, a colour.
    if (t.size() == 1 && t[0][0] != '#' && !call_of(t[0])) {
      const auto named = of_name(Theme::key(t[0]), why);
      if (!named) return std::nullopt;
      Value same = *named;
      same.written = v.written, same.line = v.line, same.file = v.file;
      return same;
    }
    auto c = colour_token(t[0], why);
    if (!c) return std::nullopt;
    for (std::size_t i = 1; i < t.size();) {
      const std::string change = Theme::key(t[i]);
      const auto amount = [&](std::size_t at) -> std::optional<double> {
        if (at >= t.size()) return why = "`" + change + "` wants a number after it", std::nullopt;
        const auto n = number_of(t[at]);
        if (!n) why = "`" + t[at] + "` is not a number, after `" + change + "`";
        return n;
      };
      if (change == "faded") {
        const auto n = amount(i + 1);
        if (!n) return std::nullopt;
        c->a *= std::clamp(*n, 0.0, 1.0);
        i += 2;
      } else if (change == "lighter" || change == "darker") {
        const auto n = amount(i + 1);
        if (!n) return std::nullopt;
        *c = mixed(*c, change == "lighter" ? Colour{1, 1, 1, c->a} : Colour{0, 0, 0, c->a}, *n);
        i += 2;
      } else if (change == "mixed") {
        if (i + 1 >= t.size()) return why = "`mixed` wants a colour and a number after it", std::nullopt;
        const auto other = colour_token(t[i + 1], why);
        if (!other) return std::nullopt;
        const auto n = amount(i + 2);
        if (!n) return std::nullopt;
        std::optional<cs::Space> in;
        i += 3;
        if (i < t.size() && Theme::key(t[i]) == "in") {
          if (i + 1 >= t.size()) return why = "`in` wants a colour space after it: oklab, oklch, srgb-linear ...", std::nullopt;
          in = cs::space_named(t[i + 1]);
          if (!in) return why = "no colour space `" + t[i + 1] + "`", std::nullopt;
          i += 2;
        }
        *c = mixed(*c, *other, *n, in);
      } else if (change == "lightness" || change == "chroma" || change == "hue" || change == "rotated") {
        if (i + 1 >= t.size()) return why = "`" + change + "` wants a number after it", std::nullopt;
        const bool angle = change == "hue" || change == "rotated";
        const auto n = angle ? angle_of(t[i + 1]) : part_of(t[i + 1], change == "lightness" ? 1 : 0.4);
        if (!n) return why = "`" + t[i + 1] + "` is not a number, after `" + change + "`", std::nullopt;
        const int part = change == "lightness" ? 0 : change == "chroma" ? 1 : 2;
        *c = in_oklch(*c, part, *n, change == "rotated");
        i += 2;
      } else {
        return why = "`" + t[i] + "` is not a change: faded, mixed, lighter, darker, lightness, chroma, hue or rotated",
               std::nullopt;
      }
    }
    v.colour = *c;
    return v;
  }

  /// The last word for a name. Where that cannot be read, the word before it counts: that of a file this one is `from`, or of
  /// what is under all of them.
  std::optional<Value> resolve(const std::string& k, std::string* why_not = nullptr) {
    const std::vector<Raw>& said = r.raw.find(k)->second;
    for (auto raw = said.rbegin(); raw != said.rend(); ++raw) {
      on_the_way.push_back(k);
      std::string why;
      auto v = evaluate(*raw, why);
      on_the_way.pop_back();
      if (v) {
        v->under = raw->under;
        done[k] = *v;
        return v;
      }
      if (!raw->under) r.problem(raw->file, raw->line, k + ": " + why);
    }
    if (why_not) *why_not = "`" + k + "` cannot be read";
    failed.insert(k);
    return std::nullopt;
  }
};

} // namespace

std::string Theme::key(std::string_view name) {
  std::string k = trim(name);
  for (char& c : k) {
    c = char(std::tolower(static_cast<unsigned char>(c)));
    if (c == '_') c = '-';
  }
  return k;
}

Theme Theme::parse(std::string_view text, std::vector<Problem>* problems, const std::string& file, const Reader& read, std::string_view under) {
  Reading r{problems, &read, {}, {}, {}, {}};
  if (!under.empty()) r.take(under, "", 0, true);
  r.take(text, file, 0);
  Working w{r, {}, {}, {}};
  Theme t;
  t._name = r.name;
  t._files = r.files;
  for (const auto& k : r.order) {
    if (auto v = w.done.contains(k) ? std::optional<Value>(w.done[k]) : w.failed.contains(k) ? std::nullopt : w.resolve(k)) {
      if (v->kind == Value::Kind::Colour) v->screen = shown(v->colour);
      t._order.push_back(k);
      t._values[k] = *v;
    }
  }
  return t;
}

const Value* Theme::value(std::string_view name) const {
  const auto it = _values.find(key(name));
  return it == _values.end() ? nullptr : &it->second;
}

bool Theme::has(std::string_view name) const { return value(name) != nullptr; }

std::optional<Colour> Theme::exact(std::string_view name) const {
  const Value* v = value(name);
  if (!v || v->kind != Value::Kind::Colour) return std::nullopt;
  return v->colour;
}

std::optional<zen::Color> Theme::colour(std::string_view name) const {
  const Value* v = value(name);
  if (!v || v->kind != Value::Kind::Colour) return std::nullopt;
  return v->screen;
}

std::optional<colour::Three> Theme::colour_in(std::string_view name, colour::Space space) const {
  const auto c = exact(name);
  if (!c) return std::nullopt;
  return colour::convert({c->r, c->g, c->b}, colour::Space::srgb_linear, space);
}

std::optional<double> Theme::number(std::string_view name) const {
  const Value* v = value(name);
  if (!v || v->kind != Value::Kind::Number) return std::nullopt;
  return v->number;
}

std::optional<std::string> Theme::words(std::string_view name) const {
  const Value* v = value(name);
  if (!v || v->kind != Value::Kind::Words) return std::nullopt;
  return v->words;
}

std::vector<std::string> Theme::names() const { return _order; }

zen::Color shown(const Colour& c) {
  cs::Three e{encode(c.r), encode(c.g), encode(c.b)};
  if (!cs::within({c.r, c.g, c.b}, cs::Space::srgb_linear, cs::Space::srgb, 0.5 / 255))
    e = cs::fit({c.r, c.g, c.b}, cs::Space::srgb_linear, cs::Space::srgb);
  const auto part = [](double v) { return int(std::lround(std::clamp(v, 0.0, 1.0) * 255)); };
  return {part(e[0]), part(e[1]), part(e[2]), int(std::lround(std::clamp(c.a, 0.0, 1.0) * 255))};
}

std::string hex_of(zen::Color c) {
  char buf[16];
  if (c.alpha == 255) std::snprintf(buf, sizeof buf, "#%02x%02x%02x", c.red, c.green, c.blue);
  else std::snprintf(buf, sizeof buf, "#%02x%02x%02x%02x", c.red, c.green, c.blue, c.alpha);
  return buf;
}

Colour exact(zen::Color c) { return from_encoded(c.red / 255.0, c.green / 255.0, c.blue / 255.0, c.alpha / 255.0); }

double contrast(zen::Color a, zen::Color b) {
  const Colour x = exact(a), y = exact(b);
  return cs::contrast(linear_of(x), cs::Space::srgb_linear, linear_of(y), cs::Space::srgb_linear);
}
double lightness(zen::Color c) { return cs::convert(linear_of(exact(c)), cs::Space::srgb_linear, cs::Space::oklab)[0]; }

} // namespace living::theme
