#pragma once

// `show <a thing>`: which thing somebody means by the words behind it. No window and no session is in here; whether there is a
// letter 174 is for whoever looks.
//
// A sentence stays a sentence: "show me what you did" names nothing that is a thing here, and is a letter to somebody. In doubt
// it is Nothing, and the line goes on as if there were no such word.

#include <cstdint>
#include <string>

namespace terminal {

struct ToShow {
  enum class What {
    Nothing,    ///< none that is known here
    All,        ///< nothing was named: what can be shown
    Letter,     ///< `n`
    LastLetter, ///< that came; `name`: from them
    Letters,    ///< a list; `name`: with them, or `about`: of that talk
    Newer       ///< what there is that is newer: `update`, and not a word behind `show`
  };
  What what = What::Nothing;
  std::int64_t n = 0;
  std::string name, about;
  /// It is meant as one of these and cannot be done so: why, and what would do. `near`: that is the whole line, for Tab.
  std::string wrong = {}, right = {};
  bool near = false;
  bool operator==(const ToShow&) const = default;
};

/// `words`: all that stands behind `show`.
ToShow to_show(const std::string& words);
/// What Enter does then, for the row under the line.
std::string said_of(const ToShow& t);
/// The line that shows it.
std::string line_of(const ToShow& t);

} // namespace terminal
