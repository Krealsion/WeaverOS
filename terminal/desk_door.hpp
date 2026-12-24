#pragma once

// The door that a program in a tab has to the prompt: the desk, opened by the word `desk`, hands lines through it, and nobody
// else can. It is two pipes without a name. Their far ends are given to that one process as it is started, by their numbers
// in WEAVEROS_DOOR, and to nothing else that this terminal starts; so no program can look for it, and nothing that a program
// prints comes near it. A line that comes through is only put where a person sees it. What it says is docs/terminal.md's.

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace terminal {

class Door {
public:
  static constexpr const char* name = "WEAVEROS_DOOR";
  static constexpr std::size_t most_row = 64 * 1024, most_rows = 64; ///< one that says more at once has no door any more

  /// `wake` is called on a thread of this object's when a row came, or the door is gone.
  explicit Door(std::function<void()> wake);
  ~Door();
  Door(const Door&) = delete;
  Door& operator=(const Door&) = delete;

  /// What the program is given: handles on Windows, descriptors on Linux; from the terminal, and to it. They are this
  /// process's own until `given`, which closes them here, once the program has them or never will.
  std::intptr_t far_end(int which) const;
  void given();

  std::vector<std::string> take(); ///< whole rows that came, without their ends
  void say(const std::string& row);
  bool open() const;

private:
  struct Impl;
  std::unique_ptr<Impl> _;
};

/// What came through it, understood.
struct Handed {
  enum class What { Nothing, Put, Shell };
  What what = What::Nothing;
  std::string id;
  std::string from;  ///< whose words they are; empty: the desk does not say
  bool named = false; ///< it says somebody's, and `from` is empty when that is no name
  std::string in;    ///< a shell's folder
  std::vector<std::string> lines;
  std::string wrong; ///< why it is refused
};
Handed handed_of(const std::string& row);
/// One row of what is said back, of names and words in turn.
std::string row_of_words(const std::vector<std::pair<std::string, std::string>>& all);

/// Words with everything in them that does not show, or is a space that parts nothing, written out as <200B>.
std::string plain_view(const std::string& s);
/// What an eye would miss in them, in words, or nothing: letters that do not show, and those of another alphabet in a word
/// that looks like one of ours.
std::string odd_in(const std::string& s);

} // namespace terminal
