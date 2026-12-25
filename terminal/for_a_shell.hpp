#pragma once

// Whether a line is one for a shell, though nobody wrote `shell` before it: "git status", "ls", "cd ..". The other way it would be a
// letter to an agent, as a sentence is, and many a sentence begins with a word that is a program too: find, sort, more, type.

#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>

namespace terminal {

/// A tool or a word of the shells that means nothing else: `git`, `ls`, `mkdir`. Small letters, no ending.
bool is_a_shells(const std::string& word);
/// "Get-ChildItem": what PowerShell's own begin with, and then a thing. "Well-Known" is none.
bool is_a_cmdlet(const std::string& word);
/// In doubt it is none, and a letter. `program`: whether one by this name is on the PATH; none: that is not known.
bool is_for_a_shell(const std::string& line, const std::function<bool(const std::string& name)>& program);

/// A word that a sentence begins with, though it may be a program too, or lie one letter beside a word of ours: "make" is no slip of
/// `take`, nor "more" of `move`.
bool is_of_every_day(const std::string& word);
/// One that somebody may write to somebody by itself: "yes", "thanks", "why". Of others one cannot know.
bool is_said_alone(const std::string& word);

/// The programs of this PC by their names, as they were when this was made: looked for beside all else, and none until that is done.
class OnPath {
public:
  OnPath();
  bool has(const std::string& name) const;

private:
  struct Is {
    std::mutex m;
    std::set<std::string> all;
  };
  std::shared_ptr<Is> _is;
};

} // namespace terminal
