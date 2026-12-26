#pragma once

// How a window is split into places, and what stands in each: a line down the middle or across it, again and again. No window
// is in here, so a test reaches all of it. As a file it is rows, each a place, and what stands deeper is in it:
//
//     buttons = no
//     split across 26.4      left of the line are 26.4 of a hundred
//       split down 60
//         decisions
//         letters  show=20  minimised=yes      out of sight, and its room is the other's meanwhile
//       you
//
// Two lines with `joint=1` behind their share are one. `you` is where one types; there is always one, and one alone.

#include <zengine/types.hpp>

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace terminal {

/// What can stand in a place, and what can be set of it.
struct WidgetOption {
  const char *name, *says, *value;
  std::vector<std::string> one_of; ///< what it can be; the file may say another number where these are numbers
};
struct WidgetKind {
  const char *id, *name, *says;
  std::vector<WidgetOption> options;
};
const std::vector<WidgetKind>& widget_kinds();
const WidgetKind* widget_named(const std::string& id);

/// Whole screens to choose from, by a name; the first is how it is when nobody has said otherwise.
struct Face {
  const char *name, *says, *rows;
};
const std::vector<Face>& faces();

enum class Way { Left, Right, Up, Down };
enum class Side { Left, Right, Above, Below, Middle };

class Arrangement {
public:
  static constexpr std::size_t most = 12; ///< places
  /// The row at the top and the bar at the foot are no places: they have colours of their own, and nothing else that is kept.
  static constexpr int top_row = -1, foot_bar = -2;

  Arrangement(); ///< `you`, and nothing else
  /// As a whole screen is when nobody has said otherwise.
  /// As it stands until somebody arranges it. Where no agent can write yet there is nothing to wait for and nobody to read of: then it is
  /// the line, and what is open.
  static Arrangement usual(bool somebody_writes = true);
  /// Of a file's text. What cannot be understood is said by its row, and something stands in its place all the same.
  static Arrangement from_text(const std::string& text, const std::string& name, std::vector<std::string>* troubles);
  std::string to_text(const std::string& about = {}) const;

  /// What places take at least, in the window's own pixels, so that in a small one there is a line to type at all the same.
  /// It goes before the shares for as long as it has to, and nothing of it is ever written down.
  struct Least {
    zen::Vector2 title{}; ///< one that is folded to its title
    double open = 0;      ///< one that is lower than this is folded, and what is beside it has the rest
    zen::Vector2 you{};   ///< where one types
  };
  struct Put {
    int place = 0;
    zen::Rectangle box;
    bool folded = false; ///< to its title
    bool away = false;   ///< there is not even room for that
  };
  /// Each place and where it is in this room, in the order in which one reads: `between` is left between two.
  std::vector<Put> boxes(const zen::Rectangle& room, double between, const Least& least) const;
  std::vector<Put> boxes(const zen::Rectangle& room, double between) const { return boxes(room, between, Least{}); }

  /// A line between two sides, each a place or several of them. Its number holds until something is split, moved or closed.
  struct Line {
    int id = -1;
    bool down = false;    ///< its sides are one above the other, so that it goes across and is moved down and up
    zen::Rectangle gap;   ///< between its sides
    zen::Rectangle room;  ///< of both
    double from = 0, to = 0; ///< where the gap may begin; of lines that are joined, where all of them may, if there is such a spot
    double at() const { return down ? gap.y : gap.x; }
  };
  std::vector<Line> lines(const zen::Rectangle& room, double between, const Least& least) const;
  /// The gap of this line begins there from now on, as near as it may, and so does that of each that is joined to it. `lines`: all
  /// of them, as they stand. Whether anything is other than it was.
  bool line_to(const std::vector<Line>& lines, int line, double at);

  // ---- joints ----
  /// Two lines or more that are one: they stand in line and move together, also in a window of another size, because it says so
  /// and not because their shares happen to fit. Whether it is another arrangement by that.
  bool join(int line, int other);
  bool can_join(int line, int other) const; ///< not those that are one already
  /// It goes by itself again, from where it stands; two that were joined are both free.
  bool part(const std::vector<Line>& lines, int line);
  std::vector<int> joined(int line) const; ///< with this one; empty when it goes by itself
  /// As much room for each of those beside one another that way.
  bool even(int line);
  /// The other lines that can stand in line with this one: they go the same way, and neither is inside a side of the other.
  std::vector<int> in_reach_of(int line) const;
  /// The line that a key of this place moves: the nearest one that lies that way across, or -1.
  int line_of(int place, Way way) const;
  /// "Decisions and Letters": the places that touch it.
  std::string between(int line) const;
  double share(int line) const;
  std::size_t count() const;
  int you() const;
  bool has(int place) const;
  const std::string& what(int place) const;
  void put(int place, const std::string& what); ///< something else there, with its options as they are by themselves
  /// A place split in two: what it holds stays left or on top, and `what` comes in the other. Its number, or -1.
  int split(int place, bool down, const std::string& what);
  bool close(int place); ///< never the one with `you`
  /// Out of sight, and in the tree where it was: what is beside it has its room meanwhile, and it comes back to just there,
  /// whatever was moved since. Never the one with `you`. Whether anything is other than it was.
  bool minimise(int place, bool down);
  bool minimised(int place) const;
  /// Taken out of where it is and put beside another one, or, `onto` 0, beside all of them; in the middle the two change places.
  /// `share`: what it has there of the room of both. What is beside it has the room it leaves. The place where one types is
  /// never taken, nor given for another: the others are put around it. False: nothing is other than it was.
  bool move(int place, int onto, Side side, double share = 50);
  /// Something new there; in the middle, in the place of what is there. Its number, or -1.
  int add(const std::string& what, int onto, Side side, double share = 50);
  /// Where something comes to that is let go here: near an edge of a place beside it, near one of the window beside all, in the
  /// middle in exchange. None: over itself, or outside.
  struct Drop {
    int onto = -1; ///< 0: all of them
    Side side = Side::Middle;
    bool operator==(const Drop&) const = default;
  };
  std::optional<Drop> drop_at(zen::Vector2 at, const zen::Rectangle& room, double between, const Least& least, double rim, int moving = 0) const;
  static constexpr double least_share = 1, most_share = 99; ///< hundredths
  /// The place one comes to from here, going that way; -1 when there is none.
  int beside(int place, Way way) const;

  /// An option of what stands there: as it was set, or by itself.
  std::string option(int place, const std::string& name) const;
  /// The colours that this place has for itself alone, by their names in a theme: `color.panel=#14202c` behind it in the file.
  std::vector<std::pair<std::string, std::string>> colours(int place) const;
  int number(int place, const std::string& name) const;
  void set(int place, const std::string& name, const std::string& value);

  bool buttons = false; ///< with buttons in it, and not rows alone
  /// Places that stand in another window now: they keep where they are in the tree, and take no room here.
  std::set<int> elsewhere;
  std::vector<int> places() const; ///< all of them, in the order in which one reads
  /// Another arrangement's places are counted from elsewhere, so that no two have one number.
  void count_from(int first);
  std::map<int, std::map<std::string, std::string>> edges; ///< what those two have, as a place has its options
  /// Where its places stand is not asked: that is the windows' matter.
  bool operator==(const Arrangement& o) const { return buttons == o.buttons && edges == o.edges && _root == o._root && _next == o._next && _nodes == o._nodes; }

private:
  struct Node {
    int place = 0;      ///< its number; 0: it is a split
    bool down = false;  ///< one above the other
    double share = 50;  ///< of the first, in hundredths
    int joint = 0;      ///< the same number as those that this line is joined to
    int a = -1, b = -1, up = -1;
    std::string what;
    std::map<std::string, std::string> set;
    bool minimised = false;
    bool operator==(const Node&) const = default;
  };
  int find(int place) const;
  bool here(int node) const; ///< whether anything of it stands in this window
  int alone_in(int node) const; ///< itself, or what is left of it where one side stands elsewhere
  void tidy_joints(); ///< what is split otherwise by now may have parted some
  void lay_all(const zen::Rectangle& room, double between, const Least& least, std::vector<Put>* places, std::vector<Line>* lines) const;
  void set_beside(int node, Node leaf, Side side, double share);
  bool stands(int place, int onto, Side side) const; ///< it is there already
  struct Laid;
  void lay(int node, const zen::Rectangle& room, Laid& out, bool away = false) const;
  zen::Vector2 need(int node, const Laid& with) const;
  bool has_you(int node) const;
  void touching(int node, bool down, bool last, std::string& out) const; ///< the names along that side of it
  void write(int node, int deep, std::string& out) const;
  std::vector<Node> _nodes;
  int _root = 0, _next = 1;
};

} // namespace terminal
