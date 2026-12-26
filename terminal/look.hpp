#pragma once

// How the terminal's own windows look: one colour for each thing that has to be told from the next, made out of a theme
// (core/theme) and the same in every window of this program.
//
//     g.fill_rectangle(row, look().chosen);
//
// A theme is words from anybody. Whatever it says, what comes out of here can be read: each ground is one on which words can
// stand, and each colour of words is brought up until it has 4.5 to 1 (WCAG) on every ground that it is drawn on. Where that
// changed something, `mended` says so in a sentence. themes.hpp finds the files.

#include <theme.hpp>

#include <zengine/ui/theme.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace terminal {

struct Look {
  /// What Zengine's own parts go by: ground, panel (a place, a card), raised (a button, a key's cap, a menu), line, text, faint,
  /// accent, on_accent, danger, rounded. Its text_size is no theme's: the person sets it, by `letters`.
  zen::Theme zen;
  // Grounds. No glyph is ever drawn on another than these, and those above.
  zen::Color title;  ///< the row with a place's name
  zen::Color chosen; ///< the row that is chosen
  zen::Color field;  ///< where somebody types, and a key's mark on a button
  zen::Color key;    ///< the cap of a key that stands by itself
  zen::Color hover;  ///< what is raised, with the mouse on it
  zen::Color picked; ///< words that are marked, or pointed at
  zen::Color kept;   ///< the card of a sentence to keep, in help
  // Words and signs.
  zen::Color ask;    ///< what waits for the person, what they would better look at, and the mode in which places are arranged
  zen::Color good;   ///< done, and as it should be
  zen::Color theirs; ///< the bar beside what somebody else wrote
  zen::Color on_key; ///< the letter on a key's cap
  zen::Color calls, calls_dark, on_calls; ///< the button of an alert, which goes from the one to the other and back, and its words
  zen::Color rim;    ///< around what is raised, and around where one types
  bool parted = true; ///< a place can be told from the window by its ground: no line is wanted between two
  int n = 0;          ///< another one with each look
  std::vector<std::string> mended; ///< what the theme wanted otherwise, each a sentence
};

/// A name that a theme can say, and what it is for: for `theme new`, and for the mistakes in one.
struct LookName {
  const char *name, *says;
  const char* under; ///< the heading that it comes after, or null
  const char* here;  ///< what it is in one place, in few words: "Its title"
};
const std::vector<LookName>& look_names();

/// A colour by the theme's name for it, as it is worn; and one turned a little, as a hand does it: in lightness from 0 to 1, in how
/// much colour there is from 0 (grey) to 0.37, and in hue by degrees, each in OKLCH.
std::optional<zen::Color> worn(const Look& l, std::string_view name);
living::colour::Three turned(living::colour::Three oklch, double lightness, double chroma, double hue);
living::colour::Three as_oklch(zen::Color c);
zen::Color of_oklch(const living::colour::Three& c);

/// The look that a theme makes. `theme` was read over `dark` (themes.hpp), so it has every name.
Look look_from(const living::theme::Theme& theme);
/// The one that counts now: `dark`, until something else is worn; and a place's own for as long as that is drawn or built.
const Look& look();
void wear(Look now);
/// The same, in which no two names have the very same colour, so that one can tell from a picture what is what: where two had, one
/// of them is another by a step of 1 in 255, which nobody sees.
Look told_apart(Look l);
/// A place wears a look of its own from here on, and for as long as there is this: `look()` is that, and so is Zengine's part of it
/// in `theme`. With none, nothing is other.
class Wearing {
public:
  Wearing(const Look* own, const zen::Theme& theme);
  ~Wearing();
  Wearing(const Wearing&) = delete;
  Wearing& operator=(const Wearing&) = delete;

private:
  const Look* _before;
  zen::Theme* _theme = nullptr;
  zen::Theme _was;
};
/// Another number for a look that is worn somewhere: what was built with the one before is built anew.
int next_look();

/// What is not the person's own, and not wrong either.
inline zen::Color amber(const zen::Theme&) { return look().ask; }

/// Every colour of words, and every ground that they are drawn on, with which of them ever stand there: whoever draws another one
/// there adds it to grounds_of first.
struct Ink {
  const char* name;
  zen::Color color;
};
struct Ground {
  const char* name;
  zen::Color color;
  std::vector<std::size_t> inks; ///< by their places in inks_of
};
std::vector<Ink> inks_of(const Look& l);
std::vector<Ground> grounds_of(const Look& l);
inline constexpr double to_read = 4.5, to_see = 3.0; ///< of words, and of a sign that has to be seen (WCAG 1.4.3 and 1.4.11)

} // namespace terminal
