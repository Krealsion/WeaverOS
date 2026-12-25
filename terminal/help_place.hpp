#pragma once

// Help as a place: a board of quests, a quest beside the room it is done in, what one knows by it, and what each word is.
// What it is made from is in help_book.hpp. The room is a program of its own (`weaveros --chore room`), spoken with in rows of
// JSON; nothing that is typed in it comes near the person's session.

#include "errand.hpp"
#include "help_book.hpp"

#include <chrono>
#include <deque>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace terminal {

/// A room as the page knows it.
struct Practice {
  struct Did {
    std::string typed, came;
    bool ok = true, ended = false;
    int n = 0, step = -1; ///< of the quest's, when this is its line
    std::vector<std::size_t> other; ///< rows that the page does not have
    std::chrono::steady_clock::time_point since{};
  };
  struct Asks {
    std::string about, says, yes, no;
    std::string yes_is = {}, no_is = {}; ///< what each means, said behind it
  };
  std::string quest;
  std::unique_ptr<Errand> talk;
  bool made = false;
  std::string why_not; ///< there is none, or no more
  std::deque<Did> did;
  std::vector<std::pair<std::string, std::string>> files; ///< and what became of each: there, new, changed, gone
  std::vector<bool> goal;
  bool done = false;
  std::optional<Asks> asks;
  /// The line that stands at its prompt, and what the room says that it comes to: the row that is under one's own line too.
  struct Means {
    std::string of, does, faint;
    bool known = false;
  } means;
  std::deque<std::pair<std::string, int>> waits; ///< typed while something else was going on
  int n = 0;
  bool runs() const { return !did.empty() && !did.back().ended; }
};

struct HelpState {
  enum class At { Board, Quest, Words, Word, Keys, Known } at = At::Board;
  std::string id; ///< of the quest, or the word
  std::vector<std::pair<At, std::string>> before;
  HelpBook book;
  terminal::Known known;
  /// Where the caret is. None: letters are marks.
  enum class Writes { None, Finder, Room, Name, Blank } writes = Writes::Finder;
  Writes before_asked = Writes::Room; ///< the room asked something, and has the keys until it is answered
  Typing finder, line, name, folder;
  std::vector<std::string> typed; ///< in the room
  std::size_t in_typed = 0;
  int hints = 0;
  std::size_t step = 0;
  std::string on, pointed; ///< the part one stands on, and the one the mouse is at
  std::string put;         ///< what came of putting the tool in
  bool put_in = false, tell_first = false;
  bool moved = false; ///< one chose for oneself since something was typed into the finder
  bool down = false;  ///< a hint came, and is to be seen
  bool shows = false; ///< what the page has of a step stands there though the room said the same
  std::set<std::string> closed; ///< reward put away, to look at the steps
  std::chrono::steady_clock::time_point quiet{}; ///< until then no letter is a mark: it was on its way to the line
  Practice room;
  int from = 0; ///< the place one came from
  /// The parts that can be stood on, in their order, as the page has them now.
  std::vector<std::string> parts;
};

} // namespace terminal
