#pragma once

// The house tour (help/tour.json): some rooms, in each of which one does something with one's own hands, and is told in one
// sentence afterwards what that was. It is played in the person's own WeaverOS and with one game all the way through. Whether
// something is done is told by what is so by then, and by nothing that was typed, as with the quests.
//
// Read and worked out here, with no window and no session, so that a test reaches it. What is seen of it is in tour_place.cpp.

#include <zengine/types.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

/// What is so just now, as far as the tour looks at it.
struct TourSees {
  bool open = false; ///< the game runs
  int ups = 0;       ///< how often the terminal came up
  std::int64_t session = 0; ///< its process
  std::string stands, looks; ///< how the places are arranged; and all colours
  std::map<std::string, std::string> live; ///< what the game keeps, by its paths, as far as it was looked at
};
struct TourStep {
  enum class Done { Open, Live, Away, Anew, Moved, Back, Looks } done = Done::Open;
  std::string say, so;   ///< what one does; and what that was. A line that one types stands in `these`
  std::string had;       ///< said instead, when the game is there and not open
  std::string lacks;     ///< said instead, while the game does not keep what is looked at
  std::string away;      ///< what stands on the screen while all else is away
  std::string opens;     ///< a value of the game's, to which the place Live is opened
  std::string live, is;  ///< the value that is looked at, and what it has to be
  double least = 0;      ///< or at least that, where `is` is empty
  bool other = false;    ///< or other than it was
  /// By what was so when it began.
  bool is_done(const TourSees& then, const TourSees& now) const;
};
struct TourRoom {
  std::string id, title;
  bool aside = false; ///< the game is put away meanwhile
  std::vector<TourStep> steps; ///< none: it is the last, and says where one goes on
  struct Row {
    std::string key, say; ///< the key by its name in the list of actions, or none
  };
  std::vector<Row> rows;
};
struct Tour {
  std::string title, says, game, absent, closed, no_net;
  std::vector<TourRoom> rooms;
  std::string wrong; ///< why there is none
  static Tour read(const std::filesystem::path& file);
  /// By its number, counted from 1, or by a word: "4", "restart". -1: there is none.
  int room(const std::string& called) const;
};

/// The file that it is read from; a check may have one of its own.
std::filesystem::path tour_file();

/// Where somebody is in it, and what was so before it: kept in a file, as one of its rooms ends this program.
struct TourKept {
  bool on = false;
  std::string room; ///< by its id; empty: it was not begun, or is over
  int step = 0;
  bool done = false; ///< that step
  std::string said;  ///< what the one before it was
  TourSees then;     ///< as that step began
  std::string stood; ///< how the places were arranged as the room began
  zen::Rectangle game; ///< the game's window as it came, where it goes back to
  struct Before {
    bool is = false;   ///< it was begun, and what follows was so then
    bool had = false;  ///< the game was here already
    bool full = false; ///< it was over a whole screen
    std::string stands, theme;
    std::string stands_left, theme_left; ///< and as one left the tour: what is otherwise since then is the person's own
  } before;
  static TourKept read(const std::filesystem::path& file);
  std::string to_text() const;
};

/// Where a window of this size stands in `room` so that it covers none of `taken`: in the middle of the largest place that is free,
/// and smaller where it has to be, in the same shape. Never larger than it is.
zen::Rectangle clear_of(const zen::Rectangle& room, const std::vector<zen::Rectangle>& taken, zen::Vector2 size);

/// A sentence in its parts: plain words, a `line` that can be typed, and a *key*.
struct TourWord {
  enum class Is { Plain, Line, Key } is = Is::Plain;
  std::string text;
  bool close = false; ///< right behind the one before, as a full stop is
  bool operator==(const TourWord&) const = default;
};
std::vector<TourWord> in_words(const std::string& say);

} // namespace terminal
