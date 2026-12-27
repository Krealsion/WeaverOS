#pragma once

// What a line means. One line in, one result out: a message ready to go, something done here, a
// program, or why it is none of them. No window and no session is in here; what the line leans on
// is handed in, so that a test reaches all of it.
//
// What is shown is what is sent: the row under the line draws this result and Enter does this
// result, and nothing is read back from the screen. `same` tells whether what Enter would do now is
// what was shown.

#include "aliases.hpp"
#include "commands.hpp"
#include "link.hpp"
#include "program.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

struct Resolved {
  enum class Kind {
    Nothing,  ///< an empty line
    Ask,      ///< `message`, and its answer is waited for
    Send,     ///< `message`, and only whether it was delivered is heard
    Local,    ///< `command`, with `given`
    Program,  ///< `given` is its command line
    Waiting,  ///< the session was asked what the shape is, and this will be one of the others
    Near,     ///< it is nearly a command's word: `right` is what it may have been meant as
    Wrong     ///< `wrong` says why, and `right` what would do, if anything
  };
  Kind kind = Kind::Nothing;
  std::string typed;
  std::vector<std::string> through; ///< the phrases it went through
  const Command* command = nullptr; ///< whose answer it is shown as
  std::vector<std::string> given;   ///< for Local and Program
  To to;
  std::optional<loom::Value> message;
  std::uint64_t session = 0;        ///< the one it was made for; 0 when it needs none
  double seconds = 30;
  std::vector<std::string> left;    ///< fields nobody gave, at their default
  bool prose = false;
  bool guessed = false;             ///< `shell`, and nobody wrote that: the line looks as if it were for one
  bool installed = false;           ///< what it names is an application that is installed
  bool own_window = false;          ///< a program: `open` and not `run`
  Start start;                      ///< a program: what is started for it, whole
  bool desk = false;                ///< a program: the desk, which has a door to the prompt (desk_door.hpp)
  std::string beware;               ///< what is to be known before Enter
  std::string note;                 ///< what was known already, said faintly
  std::string does;                 ///< for Local: what Enter does, where the word alone does not say it
  std::string wrong, right;

  /// Whether Enter does something.
  bool acts() const { return kind == Kind::Ask || kind == Kind::Send || kind == Kind::Local || kind == Kind::Program; }
};

/// What a line leans on.
struct Around {
  const Aliases* aliases = nullptr;
  Standing standing;
  std::function<std::shared_ptr<const loom::Schema>(const std::string&, std::uint32_t)> shape;
  std::function<bool(const std::string&, std::uint32_t)> no_such_shape;
  std::function<const loom::Value*(const std::string& label)> answer; ///< "r3"
  std::string prose_to;                                              ///< empty: nobody yet
  std::string prose_wrong, prose_right; ///< why nobody would read them there, and what would mend it
  std::filesystem::path folder;                                      ///< paths are from here
  std::function<Found(const std::string& command)> find;             ///< the program a command names
  std::function<bool(const std::string& name)> program = {};         ///< whether one is on the PATH; none: nobody knows
  std::function<bool(const std::string& name)> installed;            ///< whether an application is called so
  std::function<bool(const std::string& name)> is_a_text = {};       ///< and whether it is made of a text, which can be opened
  bool table = false;                                                ///< there is a maker's table to lay one on
  std::function<bool(const std::string& name)> offered;              ///< whether the list of what can be had has it
  std::function<Found()> desk;                                       ///< what `desk` starts
  std::string desk_beware;                                           ///< who else can write where it is, in words, or nothing
  std::string desk_note;                                             ///< the same, once the person has seen it
  bool older = false;                                                ///< this window is older than its own program: a newer one was built since
  bool desk_runs = false;                                            ///< in a tab: `desk` goes there
  /// A key as somebody writes it, by the name that it has here; or why no line can have it, or what it does now.
  struct KeyIs { std::string name, wrong, now; };
  std::function<KeyIs(const std::string& key)> key = {};
};

Resolved resolve(const std::string& typed, const Around& around);
/// The same surroundings with a session there, every program and a desk: what is wrong with a line even so is wrong with it on any day.
Around any_day(const Around& around);
/// Whether Enter would do the same thing.
bool same(const Resolved& a, const Resolved& b);

/// The row under the line: what Enter does, and what was left at its default, more faintly.
struct Row {
  std::string does, faint;
};
Row row_of(const Resolved& r);
/// For one that asks the session, by a word of the terminal's: what comes of it, in words for a person, and more faintly how it is
/// taken back, or that it only looks (plainly.cpp). Each value that goes along is in it.
Row plainly(const Resolved& r);
/// The same as the message that it is: "ask @living.desk living.Drop name=garden". `send` and `ask` have no other.
Row as_spoken(const Resolved& r);

/// The line that says the same words as prose, whatever they begin with.
std::string as_prose(const std::string& typed);

/// What the last word of the line may become, best first.
struct There { ///< what the session has
  std::vector<std::string> names;  ///< pieces, weaves and guests
  std::vector<std::string> roles, shapes;
  std::function<std::shared_ptr<const loom::Schema>(const std::string&, std::uint32_t)> shape;
  std::function<std::vector<std::string>(const std::string& begun)> files;
  std::vector<std::string> offers = {}; ///< applications that can be had
};
std::vector<std::string> completions(const std::string& typed, const Aliases& aliases, const There& there);

} // namespace terminal
