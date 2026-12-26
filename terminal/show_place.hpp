#pragma once

// What `show` has over the whole window: one letter whole, or a list of them (show_place.cpp).

#include "help_book.hpp"
#include "shows.hpp"
#include "written.hpp"

#include <zengine/types.hpp>

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

/// The letters that the person may read, as far as they were asked for: the session gives 200 at a time.
struct Mailbox {
  struct Read {
    std::int64_t next = 0; ///< what is newer is asked for from here
    bool whole = false;    ///< there was no more, then
  };
  AllWritten all;
  Read mine;
  std::map<std::string, Read> talks; ///< by their name: letters of theirs may be between others
  std::uint64_t ask = 0;
  std::string asked_about;           ///< the talk that it is about; empty: the person's own
  std::chrono::steady_clock::time_point looked{};
};

struct ShownHere {
  bool open = false;           ///< it lies over the places, where help does
  ToShow is;                   ///< as one thing: the last letter is that letter, by its number
  std::vector<ToShow> before;  ///< to go back to
  std::optional<ToShow> wants; ///< the letters are asked for, and it opens when they are here
  int from = 0;                ///< the place one came from
  int things = 0;              ///< so many are named in it, as it is seen
  std::chrono::steady_clock::time_point clicked{}; ///< the click that opened it, and where in the window that was
  zen::Vector2 clicked_at;
  Typing finder;               ///< in the list of letters: only those that have these words stand there
  bool finds = false;          ///< and the caret stands in it
  std::chrono::steady_clock::time_point since{}; ///< a letter on the keyboard that was on its way to the line is no mark
};

} // namespace terminal
