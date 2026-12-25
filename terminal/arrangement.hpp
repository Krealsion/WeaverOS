#pragma once

// How a window is split into places, and what stands in each: a line down the middle or across it, again and again. No window
// is in here, so a test reaches all of it. As a file it is rows, each a place, and what stands deeper is in it:
//
//     buttons = no
//     split across 26        left of the line are 26 of a hundred
//       split down 60
//         decisions
//         letters  show=20
//       you
//
// `you` is where one types; there is always one, and one alone.

#include <zengine/types.hpp>

#include <map>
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

class Arrangement {
public:
  static constexpr std::size_t most = 12; ///< places

  Arrangement(); ///< `you`, and nothing else
  /// As a whole screen is when nobody has said otherwise.
  static Arrangement usual();
  /// Of a file's text. What cannot be understood is said by its row, and something stands in its place all the same.
  static Arrangement from_text(const std::string& text, const std::string& name, std::vector<std::string>* troubles);
  std::string to_text(const std::string& about = {}) const;

  struct Put {
    int place = 0;
    zen::Rectangle box;
  };
  /// Each place and where it is in this room, in the order in which one reads: `between` is left between two.
  std::vector<Put> boxes(const zen::Rectangle& room, double between) const;
  /// The lines between places, for who drags one: along which way, and the room on both sides of it.
  std::size_t count() const;
  int you() const;
  bool has(int place) const;
  const std::string& what(int place) const;
  void put(int place, const std::string& what); ///< something else there, with its options as they are by themselves
  /// A place split in two: what it holds stays left or on top, and `what` comes in the other. Its number, or -1.
  int split(int place, bool down, const std::string& what);
  bool close(int place); ///< never the one with `you`
  /// The line that lies nearest that way moves that way, by so many hundredths.
  bool move_line(int place, Way way, double by);
  /// The place one comes to from here, going that way; -1 when there is none.
  int beside(int place, Way way) const;

  /// An option of what stands there: as it was set, or by itself.
  std::string option(int place, const std::string& name) const;
  int number(int place, const std::string& name) const;
  void set(int place, const std::string& name, const std::string& value);

  bool buttons = false; ///< with buttons in it, and not rows alone
  /// Places that stand in another window now: they keep where they are in the tree, and take no room here.
  std::set<int> elsewhere;
  std::vector<int> places() const; ///< all of them, in the order in which one reads
  /// Another arrangement's places are counted from elsewhere, so that no two have one number.
  void count_from(int first);
  bool operator==(const Arrangement&) const = default;

private:
  struct Node {
    int place = 0;      ///< its number; 0: it is a split
    bool down = false;  ///< one above the other
    double share = 50;  ///< of the first, in hundredths
    int a = -1, b = -1, up = -1;
    std::string what;
    std::map<std::string, std::string> set;
    bool operator==(const Node&) const = default;
  };
  int find(int place) const;
  void lay(int node, const zen::Rectangle& room, double between, std::vector<Put>& out) const;
  bool here(int node) const; ///< whether anything of it stands in this window
  void write(int node, int deep, std::string& out) const;
  std::vector<Node> _nodes;
  int _root = 0, _next = 1;
};

} // namespace terminal
