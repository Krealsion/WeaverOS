#pragma once

// Things in words (things.hpp) for the parts that draw words: which of them are things, where the mouse is at one, and what a
// click and the right button do. One for the whole window; each part that draws words asks it, and none does anything itself.

#include "things.hpp"

#include <zengine/ui/components.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

/// The smallest box that has both in it.
inline zen::Rectangle around(const zen::Rectangle& a, const zen::Rectangle& b) {
  const double x = std::min(a.x, b.x), y = std::min(a.y, b.y);
  return {x, y, std::max(a.right(), b.right()) - x, std::max(a.bottom(), b.bottom()) - y};
}

/// A row of a thing's menu: one that is read, or a deed. What would be run stands there whole, in letters that are all as wide,
/// where no two of them look alike.
struct MenuRow {
  std::string words;
  std::function<void()> act = {}; ///< none: it is only read
  bool strong = false;            ///< the line itself
  bool enabled = true;
  bool line_before = false;
  std::string key = {};           ///< that does the same, beside it
};

/// What a click does something to: words that are a thing, or all of a row. Where it begins, in its window.
struct Takeable {
  std::optional<Thing> thing;
  std::string from; ///< whose words they are
  std::string row;  ///< by its name in its place, where it is a row
  zen::Rectangle box;
  bool same(const Takeable& other) const { return thing == other.thing && from == other.from && row == other.row; }
};

struct Hands {
  /// The things in somebody's words; and a number that goes up when it may be others by now.
  std::function<std::vector<Thing>(const std::string& words, bool whole)> find;
  std::uint64_t news = 1;
  /// `all`: those of the same words. `from`: whose they are.
  std::function<void(const Thing& one, const std::vector<Thing>& all, const std::string& from)> click;
  std::function<std::vector<MenuRow>(const Thing& one, const std::vector<Thing>& all, const std::string& from)> menu;
  /// Opens it, as every menu here opens and closes.
  static void open(zen::Interface& in, std::vector<MenuRow> rows, zen::Vector2 at);
  bool rims = false; ///< buttons are shown, and so is what can be pressed here

  struct Pointed {
    Thing thing;
    std::string from;
    zen::Rectangle box;    ///< where it stands in the window, with all its rows
    std::chrono::steady_clock::time_point since{}, seen{};
    bool quiet = false;    ///< it was clicked: the card has said what it had to say
  };
  std::optional<Pointed> pointed;
  /// Said in each step by whom the mouse is over: the thing it is at, or that there is none.
  void at(const Thing* one, const std::vector<Thing>& all, const std::string& from, const zen::Rectangle& box);

  /// How a thing looks: a thin line under it, or a rim where there are buttons, and more when the mouse is at it.
  void draw(zen::Graphics& g, const zen::Theme& t, const zen::Rectangle& box, bool on) const;
  static void draw_one(zen::Graphics& g, const zen::Theme& t, const zen::Rectangle& box, bool on, bool rims);
  bool is_at(const Thing& one, const std::string& from) const { return pointed && pointed->thing == one && pointed->from == from; }
};

/// What the thing is that the mouse rests at, in a few rows beside it, over all else.
class ThingCard : public zen::Component {
public:
  struct Row {
    std::string words;
    enum class Tone { Plain, Strong, Faint, Look } tone = Tone::Plain;
  };
  ThingCard(Hands* hands, std::function<std::vector<Row>(const Hands::Pointed&)> tell);
  std::string words() const override; ///< what it says now, for a check; nothing when it is not there

protected:
  bool covers() const override { return false; }
  void update(double dt) override;
  void draw(zen::Graphics& g) override;

private:
  Hands* _hands;
  std::function<std::vector<Row>(const Hands::Pointed&)> _tell;
  std::vector<Row> _rows;
  std::optional<Hands::Pointed> _for;
  std::chrono::steady_clock::time_point _told{};
};

} // namespace terminal
