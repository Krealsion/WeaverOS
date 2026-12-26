#pragma once

// What a shell says of itself: that it stands at its prompt, how the line before went, where it is. Its prompt says so by a mark that
// is never shown, with a word in it that only this tab and its prompt know, so that nothing a program writes passes for it.
//
// So nothing is guessed. A shell that says nothing, as its prompt was replaced or it is one that we cannot ask, is known to say
// nothing, and what hangs on it is left to the person.

#include <cstdint>
#include <string>

namespace terminal {

struct ShellSays {
  bool says = false;          ///< it has, once
  bool at_prompt = false;     ///< it waits for a line; what we send it since is the pane's to know
  std::uint64_t prompts = 0;  ///< how often it came to its prompt
  bool ran = false;           ///< the line before was run, and not only thrown away
  bool good = true;           ///< and nothing in it went wrong
  long long code = 0;         ///< of the program that ended last, or 0
  std::string prompt;         ///< the words that stand before what one types, as far as it says them
  std::string in;             ///< the folder that it is in

  /// The words of one mark, with everything behind its number. One with another word in it is nobody's.
  void hears(const std::string& mark, const std::string& word);
};

/// A word that nobody guesses.
std::string new_word();
/// What Windows' PowerShell does as it begins, to say so: the person's own prompt is shown as it is, with the marks around it.
std::string powershell_says(const std::string& word);
/// The same for bash, by what stands around it as it begins.
std::string bash_says(const std::string& word);

} // namespace terminal
