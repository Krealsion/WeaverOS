#pragma once

// A terminal in this one's place: the program at the same path, which may have been built anew since, opens over this
// one with what is on it, and only then does this one end. When the other does not come up, this one goes on as if
// nothing had been. `restart`, and `update` when a newer terminal was built with it.

#include "editor.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace terminal {

/// What goes from one to the other, by a file in the person's own folder that is gone right after.
struct Carried {
  std::vector<Said> said;
  std::string line;               ///< what stood on it
  std::int64_t next_label = 0;    ///< so that no answer is called as an earlier one was
  std::string follows;            ///< the log that is followed, and from where
  std::int64_t follows_from = -1; ///< -1: none is
  std::vector<std::string> own;   ///< for the person's own log, and not in it yet
  std::int64_t x = 0, y = 0;      ///< where the window is
  bool desk = false;              ///< the desk was open
  bool full = false;              ///< it was over a whole screen
  bool write() const;
  static bool read(Carried* to);
  static void forget();
};

/// The one that is to come, as the one before it sees it.
class Next {
public:
  /// `after`: how long it may take to come up, in seconds.
  explicit Next(double after = 10);
  ~Next(); ///< one that is not up by then is ended
  enum class Is { Opening, Up, Failed };
  Is look();
  const std::string& why() const { return _why; } ///< it failed

private:
  void* _process = nullptr;
  void* _up = nullptr;
  unsigned long long _until = 0;
  std::string _why;
  bool _came = false;
};

/// The one before, as the one that comes sees it (`--again <its process>`).
class Before {
public:
  explicit Before(unsigned long process);
  ~Before();
  void i_am_up();
  bool gone(); ///< or not within five seconds
private:
  void* _process = nullptr;
  unsigned long _id = 0;
  unsigned long long _until = 0;
};

} // namespace terminal
