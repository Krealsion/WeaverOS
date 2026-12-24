#pragma once

// A line taken apart into words, as Loom's own terminals do it (zen/terminal/input_lex.hpp): at
// spaces, with what is in "double quotes" kept together. This keeps where each word stood too, for
// what is said back exactly as it was typed.

#include <string>
#include <vector>

namespace terminal {

struct Word {
  std::string text;
  bool quoted = false;
  std::size_t begin = 0, end = 0;
};
/// `open`: a quote was not closed.
std::vector<Word> words_of(const std::string& line, bool* open = nullptr);
std::string trimmed(const std::string& s);
/// Small letters, of the plain alphabet alone.
std::string small(std::string s);
/// Words with nothing left in them that steers, hides or turns around what is beside it: such a letter
/// is shown as a sign for itself. A new line is one too, unless `lines`.
/// The one word there is here for what goes by several names elsewhere: `exit` and `close` are `quit`, `cls`
/// is `clear`, `?` is `help`. The whole line, or it is left as it is: "close the door" is somebody's words.
/// The same in the terminal and in root.
std::string usual(const std::string& line);
std::string harmless(const std::string& s, bool lines = false);
/// Whether somebody can be called this in a session.
bool good_name(const std::string& s);
/// A command's own word, `send` and the like among them.
bool is_reserved(const std::string& word);
/// One of WeaverOS's own text programs, which opens in a tab by its own word: `logs`, `needs`, and the git windows: `push`, `commit`, `commits`, `pulls`.
bool opens_in_a_tab(const std::string& word);
/// A PATH of Windows': this one, and the folders of the others that it has not, in large or small letters. They go to its end,
/// but before the folder in which Windows has a `python` of its own that only offers the Store.
std::string with_folders_of(std::string path, const std::vector<std::string>& others);

} // namespace terminal
