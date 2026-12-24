#pragma once

// Keeping the session up: it is started, waited for and started again, and each time it ends is written
// into the home's keeper.log, with what brought it down.

#include <filesystem>
#include <string>
#include <vector>

namespace keeper {

/// How the next start is to be, told from how the last ones ended.
///
/// One that fails within ten seconds is started again after a wait that grows to a minute; a new program
/// that does so three times running gives way to the one before it; and when the session goes down four
/// times running, each time within a minute and a half, it is started with nothing in it. One that finds no display is
/// waited for alike, and counts for neither.
class Course {
public:
  static constexpr double quick = 10, soon = 90, most_wait = 60;
  struct Next {
    double wait = 0;          ///< seconds
    bool put_back = false;    ///< the program before this one is to run again
    int failed_in_a_row = 0;  ///< those that did not get going
  };
  void new_program() { _fresh = true, _quick = 0; }
  Next ended(unsigned long code, double seconds_up);
  /// It was put back: the count begins again. Where there was none to put back, the wait stands.
  void was_put_back() { _fresh = false, _quick = 0; }
  bool alone() const { return _down >= 4; }
  int down_in_a_row() const { return _down; }

private:
  bool _fresh = false;
  int _quick = 0, _down = 0;
};

/// What brought it down, in words: from its exit code, and what it wrote into its log since it started.
std::string brought_down(unsigned long code, const std::vector<std::string>& log);
std::string lasting(double seconds); ///< "1d 2h 3m 4s"
/// `<home>/session.args`: one word a line; empty lines and those with # are left out.
std::vector<std::string> session_args(const std::filesystem::path& home);

/// Until keeper.stop is there and the session has ended. What the program exits with.
int keep(const std::filesystem::path& home);

} // namespace keeper
