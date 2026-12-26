#pragma once

// The commands a person types, as one table: the word, what it wants after it, the message it
// becomes and to whom, and how its answer is shown. The words are guest.py's, so that a person and
// an agent learn one set.

#include <zen/value.hpp>

#include <string>
#include <vector>

namespace terminal {

/// One thing a command wants. `me` as a person's name is the one who types it.
struct Wants {
  enum class What {
    Word,     ///< one word, or several in quotes
    Rest,     ///< all that is left of the line, as it is typed
    Each,     ///< every word that is left, each for itself
    Path,     ///< a file, made whole from the terminal's own folder
    Place,    ///< the same, or the word `back`
    Number,
    Flag      ///< true when it is there
  };
  std::string field; ///< of the message; for a command done here, only its name
  What what = What::Word;
  std::string given = {}; ///< what it is when it is left out
  bool must = true;       ///< it cannot be left out
  std::string option = {}; ///< "--about": found by this and not by its place
};

struct Command {
  std::string word;
  std::string help;
  /// Whom it asks and with what; no shape: it is done here, or by weaveros.py.
  std::string role, shape;
  std::vector<Wants> wants;
  /// The answer as lines. Null: as `shown` has it.
  std::vector<std::string> (*show)(const loom::Value& answer) = nullptr;
  double seconds = 30;
  std::uint32_t version = 1;
  /// Fields that this word settles by itself, such as how many entries `log` asks for.
  std::vector<std::pair<std::string, std::string>> fixed = {};
};

const std::vector<Command>& commands();
const Command* command_named(const std::string& word);
/// What `live` comes to with more than a name after it: all that was changed, a value that is to be another, and a change that is
/// taken back or kept.
enum class LiveLine { All, Change, End, Give, Lay };
const Command& live_line(LiveLine what);
/// `open garden keep`: the text that it runs by becomes its next version.
const Command& keep_line();
/// "load <name> <path> [--assets <folder>] [--watch]"
std::string usage(const Command& c);
/// All of them with their parts as JSON, for what holds help/ against them (kit/checks/book.py).
std::string as_json();
/// Any value as lines, for an answer no command has a way of its own to show.
std::vector<std::string> shown(const loom::Value& v);

/// Whether the host has a console of its own here (root_window.cpp). Where it has none, `lift` is said here and the session's
/// dialog asks whether it is to be.
inline constexpr bool root_is_there =
#if defined(_WIN32)
    true;
#else
    false;
#endif
/// One value of a field, in a line's own way of writing it.
std::string as_typed(const loom::Cell& c);

} // namespace terminal
