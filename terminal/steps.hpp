#pragma once

// What was changed in how a window is split, and in its colours, step by step, each with its name: taken back and done again. No
// window is in here, so a test reaches all of it. Whether there are buttons is no such step: its own key goes there and back.

#include "arrangement.hpp"

#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

/// One colour of a theme (themes.hpp), as its file says it: that alone is taken back, and whatever else somebody wrote there stays.
struct Colouring {
  std::string theme, name;
  std::string value; ///< empty: the file has no row for it
  bool operator==(const Colouring&) const = default;
};

class Steps {
public:
  using Clock = std::chrono::steady_clock;
  static constexpr std::size_t most = 100; ///< of which the oldest goes
  static constexpr auto one_go = std::chrono::milliseconds(1500);

  /// "the line between You and Letters moved": what is so now, and how it was. Nothing when that is the same. `run`: a key that
  /// is pressed again and again makes one step of all it did under that word, as long as nothing comes between and it goes on.
  void did(std::string name, const Arrangement& before, const Arrangement& now, const std::string& run = {}, Clock::time_point at = Clock::now());
  /// The same of a colour. The places are as they are, before it and after.
  void did(std::string name, const Arrangement& places, const Colouring& before, const Colouring& now, const std::string& run = {}, Clock::time_point at = Clock::now());
  /// What comes back, and its name; false: there is nothing. The buttons stay as they are in `now`. `colour`: it was one of those.
  bool back(Arrangement& now, std::string* name, std::optional<Colouring>* colour = nullptr);
  bool forth(Arrangement& now, std::string* name, std::optional<Colouring>* colour = nullptr);
  std::string next_back() const { return _at ? _all[_at - 1].name : std::string{}; } ///< by its name, or nothing
  std::string next_forth() const { return _at < _all.size() ? _all[_at].name : std::string{}; }

private:
  struct Step {
    std::string name, run;
    Arrangement before, after;
    std::optional<Colouring> was = {}, is = {};
    Clock::time_point at{};
  };
  void add(Step step);
  /// The last one goes on: the same key, at once again.
  bool goes_on(const std::string& run, Clock::time_point at) const { return !run.empty() && _at > 0 && _at == _all.size() && _all.back().run == run && at - _all.back().at < one_go; }
  std::vector<Step> _all;
  std::size_t _at = 0; ///< so many of them count; those after it were taken back
};

/// What stands in a place, as a person says it: "Letters", "You", "an empty place".
std::string called(const Arrangement& a, int place);

} // namespace terminal
