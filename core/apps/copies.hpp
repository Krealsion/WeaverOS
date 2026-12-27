#pragma once

// What an application kept, set aside whole before another build of it is given that: a row of them over time, each a folder of its own.
//
//     <home>/copies/jar/now.json                      which build what is kept now is of, and what that one knows nothing of
//                      /20261227-091208Z/copy.json    of which build, when, and why it was made
//                                       /kept/held/jar.held, kept/saves/jar ...   as they lay in the home
//
// It is made whatever the other build is: a newer one, the one before, one that was only compiled again, or another program by the same name. That
// a number means something else there cannot be seen from outside, so nobody asks whether a copy is needed. None is ever written over. Which of
// them go, as there are more and more, is `too_many`'s to say.
//
// The row is of whatever is kept by that name, and goes with it and not with the application: it is there still when that is taken out.

#include "folder.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace living::apps {

/// What the code is, and with one that plays a text that text as well; and how a person calls it.
struct Build {
  std::string id, called;
};

struct Copy {
  std::string name;       ///< its folder's, by which the row is in order: when it was made
  Build of;               ///< that kept it; its id is empty where nobody wrote that down
  std::string at, why;    ///< for a person: when, by the clock on the wall, and what came then
  std::int64_t when = 0;  ///< the same in seconds since 1970
  std::uintmax_t bytes = 0;
  bool missed = false;    ///< something in it had no place in the build that came
  std::string set_since;  ///< as in Now, when it was made
};

/// Whether two builds are one text, played by the same player or by another.
bool same_text_in(const std::string& a, const std::string& b);

class Copies {
public:
  /// `step` is called before each change to the disk, as in Folder.
  Copies(fs::path home, std::string name, std::function<void()> step = {});

  struct Now {
    Build is;
    std::string lacks;      ///< what it knows nothing of, in words, and what brings that back; or empty
    std::int64_t since = 0; ///< when that was found
    std::string unkept;     ///< what its person is to read as it begins the next time: of what was done in it something could not be kept
    /// The copy that was made as another program came, which began with nothing set; empty: there was none. Where two have the same here, what was
    /// set in the one went on in the other, and is of no version; where not, each has its own.
    std::string set_since;
  };
  std::optional<Now> now() const;
  bool now_is(const Now& now, std::string* why) const;
  /// This build goes on with what is kept now, and nothing is missing in it. `set_as_in`: a copy, out of which what was set was put back.
  bool taken_by(const Build& is, std::string* why, const std::string& set_as_in = {}) const;

  std::vector<Copy> all() const; ///< the newest first
  /// `any_player`: of one that is a text it may have been played by another player, as it kept the same names.
  std::optional<Copy> newest_of(const std::string& build, bool any_player = true) const;
  fs::path in(const std::string& copy) const { return _where / copy / "kept"; } ///< what was kept, laid out as in the home
  /// The state in it, as `held` had it, or nothing.
  std::string state_in(const Copy& copy) const;

  /// What is kept now, set aside: whole, or not there and false. Where nothing is kept, or the newest one has the very same of the same
  /// build, there is nothing to do. `made` is the one that has it then, and `is_new` whether it was made now.
  bool make(const Build& of, const std::string& for_what, std::optional<Copy>* made, bool* is_new, std::string* why) const;
  void missed(const Copy& copy, bool is = true) const; ///< something in it was missing in what came; or it is there again
  void take_away(const Copy& copy) const;
  /// Those that are too many go. `here`: the builds that are there to go back to.
  void thin(const std::set<std::string>& here, std::int64_t now) const;
  /// In the place of what is kept now, which is to be set aside before. `settings`: also what somebody set. That is theirs and of no version, so
  /// it goes back only where they said themselves that all is to be as it was, or where what is set now is another program's.
  bool put_back(const std::string& copy, std::string* why, bool settings) const;
  /// Nothing is set of it any more: another program came, and what was set is in the copy that was made before.
  bool unset(std::string* why) const;
  bool remove(std::string* why) const; ///< all of them
  bool any() const;

private:
  bool say(const fs::path& to, const Copy& copy) const;
  fs::path _home, _where;
  std::string _name;
  std::function<void()> _step;
};

/// Which of a row, the newest first, are not needed any more. There stay: the last five; the last of each build in `here`; the last ten in which
/// something was missed; and the first of each hour for a day, and of each day for a month, as that is from before what was tried in it. Whatever is
/// more than 200 MB together goes, the oldest first, but for the last two and the last of each build in `here`.
std::vector<Copy> too_many(const std::vector<Copy>& row, const std::set<std::string>& here, std::int64_t now);

} // namespace living::apps
