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
  std::string more = ">> ";   ///< and those before a further row of the same line: PowerShell's, until a shell says its own
  std::string in;             ///< the folder that it is in

  /// The words of one mark, with everything behind its number. One with another word in it is nobody's. `before`: what stood in its
  /// row where it was written, for a shell that says no words of its prompt.
  void hears(const std::string& mark, const std::string& word, const std::string& before = {});

private:
  bool _told = false; ///< how the line before went, since it was last at its prompt: a prompt that is only drawn again is no new one
};

/// A word that nobody guesses.
std::string new_word();
/// What Windows' PowerShell does as it begins, to say so: the person's own prompt is shown as it is, with the marks around it.
std::string powershell_says(const std::string& word);
/// The same for bash: its PROMPT_COMMAND, as it stands around it when it begins. No program that is started from there gets it.
std::string bash_says(const std::string& word);

} // namespace terminal
