#pragma once

// A theme: colours, sizes and words found by name, read from a text that somebody wrote. One name a row:
//
//     theme Paper                       # what the theme is called, shown to the person
//     from light.theme                  # start from another file's names; any of them said again here wins
//     ground: #f6f1e7
//     accent: #b4532a
//     line: text faded 0.15             # another name's colour, changed
//     calendar.today: accent mixed panel 0.8
//     rounded: 8
//
// A colour is written in any standard colour.hpp knows, as CSS Color 4 writes it: `#rgb`,
// `#rrggbb`, `#rrggbbaa`; `rgb(r g b)` (0 to 255), `hsl(h s l)`, `hwb(h w b)`, `hsv(h s v)` (0 to
// 100 after the hue), `lab(L a b)`, `lch(L C H)`, `oklab(L a b)`, `oklch(L C H)`,
// `color(display-p3 r g b)` (or srgb, srgb-linear, a98-rgb, prophoto-rgb, rec2020, xyz-d65,
// xyz-d50; 0 to 1), `cmyk(c m y k)`, `kelvin(2700)` (the white of that light); a percentage of each
// part's own whole, an alpha after `/`, commas between are fine. Or another name's colour, or
// `readable(<colour>)` (black or white, whichever is read better on it; or the best of the
// colours named after it). After it, any of `faded n`, `mixed <colour> n` (`in oklch` and the like
// to mix there), `lighter n`, `darker n`, and in OKLCH `lightness n`, `chroma n`, `hue deg`,
// `rotated deg`, in order. A number is a number; words are in quotes. A name is letters, digits, `.`, `-` and `_` (`_` read as `-`, either case).
// `#` and a space, or `#` ending a line, begin a comment; `#` and a digit is a colour.
//
// What each name means is said once when the text is read: names refer to names wherever they
// are in it, and to the last word said for a name, after `from` too, so a theme that changes
// only `accent` changes whatever is worked out from `accent` as well.
//
// This is the reader of the older kit's core/theme, so that its themes are read here as well. It opens no file: a name after
// `from` goes to whoever calls it. As a theme may be anybody's, what is read has bounds: how large it is, how many names, how
// deep one comes from another, and how large a number.

#include "colour.hpp"

#include <zengine/types.hpp>

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace living::theme {

/// What could not be read: the file, its row (from 1; 0 for the file as a whole) and why.
struct Problem {
  std::string file;
  int line = 0;
  std::string words;
};

/// A colour as the theme works with it: light itself on sRGB's primaries (linear, not the curve a
/// screen is sent), any size, so a colour wider than sRGB is kept until it is shown; and alpha.
struct Colour {
  double r = 0, g = 0, b = 0, a = 1;
  bool operator==(const Colour&) const = default;
};

/// One value a name has: a colour, a number or words.
struct Value {
  enum class Kind { Colour, Number, Words };
  Kind kind = Kind::Colour;
  Colour colour;
  double number = 0;
  std::string words;
  zen::Color screen;    ///< a colour as the screen is sent it, worked out when it was read
  std::string written;  ///< as the file wrote it
  int line = 0;
  std::string file;
  bool under = false;   ///< no file said it: it is what counts where the theme says nothing
};

/// Reads a file another names with `from`, by the name written there; nothing when there is none.
using Reader = std::function<std::optional<std::string>(const std::string& name)>;

class Theme {
public:
  /// Reads a theme's text. What cannot be read is said in `problems` by its row; the word before it for that name counts then,
  /// if there is one, and the rest is read. `file` names the text in problems; `read` finds files named by `from`.
  ///
  /// `under` is read first, as what counts where neither the text nor what it is `from` says anything: what is worked out there
  /// is worked out anew from the names that the theme does say.
  static Theme parse(std::string_view text, std::vector<Problem>* problems = nullptr, const std::string& file = "", const Reader& read = {}, std::string_view under = {});

  /// What the theme calls itself (`theme <words>`), or empty.
  const std::string& name() const { return _name; }
  /// Every file read for it: its own first, then those `from` named.
  const std::vector<std::string>& files() const { return _files; }

  /// The colour of that name, as the screen is sent it. Nothing when the theme has none.
  std::optional<zen::Color> colour(std::string_view name) const;
  zen::Color colour(std::string_view name, zen::Color otherwise) const { return colour(name).value_or(otherwise); }
  /// The colour as worked out, before the screen is thought of.
  std::optional<Colour> exact(std::string_view name) const;
  /// The colour said in a standard: `colour_in("accent", Space::oklch)`.
  std::optional<colour::Three> colour_in(std::string_view name, colour::Space space) const;
  std::optional<double> number(std::string_view name) const;
  double number(std::string_view name, double otherwise) const { return number(name).value_or(otherwise); }
  std::optional<std::string> words(std::string_view name) const;
  bool has(std::string_view name) const;
  /// Every name, in the order first said.
  std::vector<std::string> names() const;
  const Value* value(std::string_view name) const;

  /// A name as it is looked up: either case, `_` as `-`.
  static std::string key(std::string_view name);

private:
  std::string _name;
  std::vector<std::string> _files;
  std::vector<std::string> _order;
  std::map<std::string, Value, std::less<>> _values;
};

/// The colour a screen is sent for an exact one: sRGB's curve; a colour wider than sRGB brought
/// within it as CSS does (colour::fit), its lightness and hue kept.
zen::Color shown(const Colour& c);
/// The exact colour of one a screen is sent.
Colour exact(zen::Color c);
/// `#rrggbb`, or `#rrggbbaa` where something is seen through it.
std::string hex_of(zen::Color c);
/// WCAG 2's contrast between two that nothing is seen through, 1 to 21, and the lightness of one in OKLab, 0 to 1.
double contrast(zen::Color a, zen::Color b);
double lightness(zen::Color c);

} // namespace living::theme
