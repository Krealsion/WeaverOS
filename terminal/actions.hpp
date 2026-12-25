#pragma once

// Each thing that one can do in the terminal by a key, once: its name, a sentence, its key and where it counts. The keys that
// the window hears, what `keys` and `help` say, the marks beside things and the words on buttons are all made from this one
// list, so none of them can say what another does not. A person gives an action another key in keys.txt.

#include "keys.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace terminal {

struct Action {
  enum class Where {
    Anywhere, ///< also while a program in a tab has the keys
    You,      ///< at the line
    Tab,      ///< in a program's tab
    Place,    ///< in a place with something of WeaverOS's own in it
    Line,     ///< the line's own, which no other key does: said here, and not to be changed
    Thing     ///< with something that is named in a letter or an answer (things.hpp): by the mouse, and in its menu
  };
  const char* id;    ///< by which keys.txt names it
  const char* name;  ///< as a button has it
  const char* says;
  const char* keys;  ///< with a comma between two
  Where where = Where::Anywhere;
  const char* other = ""; ///< what somebody looks for who calls it otherwise
};
const std::vector<Action>& actions();
const Action* action_named(std::string_view id);

/// Keys that are pressed together.
struct Chord {
  zen::Key key = zen::Key::None;
  bool ctrl = false, shift = false, alt = false;
  bool operator==(const Chord&) const = default;
  bool is(const Stroke& s) const;
};
/// Where a sign stands on the keyboard as it is set now (place.hpp's key_with); by itself where it is on most.
inline zen::Key (*key_of_sign)(char sign, zen::Key usual) = nullptr;
/// "Ctrl+Shift+D". Its key is None when that is none.
Chord chord_of(std::string_view words);
/// As a row of an alias's names it: "Ctrl+Shift+D", by the place on the keyboard.
std::string name_of(const Chord& chord);

/// Whether a person's own line can stand on a key (aliases.hpp): the key by its name here, or why none can; and what it does at the
/// line until then, for them to know that it would not do that any more.
struct KeyForLine { std::string name, wrong, now; };

class Keys {
public:
  Keys() { settle(); }
  /// With what the person wrote: rows `full = F10`, as config.txt has them. One that is not there changes nothing.
  static Keys read(const std::filesystem::path& file);
  static Keys from(const std::string& text);

  /// Whether this action's key went down in one of these. A key that is held counts once.
  /// `in_tab`: a program has the keys. Then one with neither Ctrl nor Alt is the program's, and with Ctrl+Shift it is this.
  bool pressed(std::string_view id, const std::vector<Stroke>& strokes, bool in_tab = false) const;
  /// Whether it is some action's key at the line, and so not the line's own.
  bool wants(const Stroke& s) const;
  /// The chords of an action, and its first as words for a mark: "F11", or nothing when it has none.
  const std::vector<Chord>& chords(std::string_view id) const;
  std::string of(std::string_view id, bool in_tab = false) const;
  const std::vector<std::string>& troubles() const { return _troubles; }
  KeyForLine for_line(const std::string& key) const;
  /// All of them, for `keys`: in groups, each with its key and its sentence.
  std::string shown() const;
  /// The file as it is made: every action with its sentence, behind a #.
  static std::string made();

private:
  void settle();
  std::vector<std::vector<Chord>> _chords; ///< by the action's place in the list
  std::vector<std::string> _words, _troubles;
};

} // namespace terminal
