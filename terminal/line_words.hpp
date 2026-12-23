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
std::string harmless(const std::string& s, bool lines = false);
/// Whether somebody can be called this in a session.
bool good_name(const std::string& s);
/// A command's own word, `send` and the like among them.
bool is_reserved(const std::string& word);

} // namespace terminal
