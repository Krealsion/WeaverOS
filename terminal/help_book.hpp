#pragma once

// The book that help is made from (help/ beside the program): quests, what each word is for, and where one looks for them.
// Read here, and nothing of it is drawn here, so a test reaches all of it. What a word is stands in commands.cpp and is not
// said a second time: an entry of the book adds to it.

#include "commands.hpp"
#include "keys.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace terminal {

struct HelpPart {
  std::string of, is; ///< words that stand in a line or in what came of it, and what they are
  std::string in = {}; ///< "type", "shows" or "asks"; empty: the line, and else what came
};
struct HelpStep {
  std::string say, type, press, look, at, answer, real, so;
  std::string drag = {}, to = {}; ///< a folder that is dragged somewhere, by nobody of WeaverOS's
  std::vector<std::string> shows, asks; ///< what came out; and what WeaverOS's own window asked before
  std::vector<HelpPart> parts;
};
/// Something that one learns by doing it. Whether it is done is told by what is so in the room, and by nothing that was typed.
struct Quest {
  /// An alias. `<folder>` in its line is a blank that the person fills in before it comes to anything: nothing that would
  /// only happen to be right on somebody's PC stands in a book.
  struct Tool {
    std::string name, line, is, blank; ///< `blank`: what is wanted in it, as a sentence
  };
  std::string id, title, use, wish, goal, know;
  std::string waits; ///< for what it cannot be done yet: then it is on no board, and in the book all the same
  std::vector<std::string> goals; ///< a sentence for each thing that has to be so; none: it is read, and not done
  std::vector<std::string> find, hints, then, plays;
  std::vector<HelpStep> steps;
  struct Way {
    std::string say;
    std::vector<HelpStep> steps;
  };
  std::vector<Way> ways; ///< others, and what came of them
  std::optional<Tool> tool;
  int minutes = 0;
  std::filesystem::path file;
};
struct HelpEntry {
  std::string use;
  std::map<std::string, std::string> parts, without; ///< by the names that commands.cpp has; and what is so when it is left out
  std::string changes; ///< "looks", "changes" or "asks"
  std::vector<std::string> find;
  std::vector<HelpStep> comes, wrong;
  std::vector<std::pair<std::string, std::string>> beside;
};
struct HelpDoor {
  std::string id, title, says;
  std::vector<std::string> quests, words, keys, later;
};

class HelpBook {
public:
  /// A file that cannot be read is left out, and said in `troubles`.
  static HelpBook read(const std::filesystem::path& folder);
  std::vector<HelpDoor> doors;
  std::map<std::string, Quest> quests;
  std::map<std::string, HelpEntry> words;
  std::vector<std::string> troubles;
  const Quest* quest(const std::string& id) const;
  const HelpEntry* entry(const std::string& word) const;
  std::vector<const Quest*> with(const std::string& word) const; ///< the quests that have this word in a step
};

struct FoundInHelp {
  enum class Is { Quest, Word, Key } is = Is::Quest;
  std::string id, title, says;
  int counts = 0;
};
/// By a few letters of what somebody wants to do: each word typed begins a word of what is found. The best first.
std::vector<FoundInHelp> find_in(const HelpBook& book, const std::string& typed);

/// A part of a line that has something to say of itself.
struct Told {
  std::size_t from = 0, to = 0;
  std::string of, is;
  bool operator==(const Told&) const = default;
};
/// Of a line of WeaverOS's: first by what the step says, and what it does not say by the word's entry and by the word itself.
/// `step`: null for a line that somebody just typed.
std::vector<Told> parts_of(const std::string& line, const HelpStep* step, const HelpBook& book);
/// Of what came ("shows"), or of what was asked ("asks"): by what the step says.
std::vector<Told> parts_of_shown(const std::string& shown, const HelpStep& step, const char* in = "shows");
/// The word that a line begins with, "log find" and not "log", or nothing.
const Command* command_of(const std::string& line);
/// What may stand for one part of a word, in a sentence.
std::string says_of(const Wants& w, const HelpEntry* e);

/// The folder that somebody wrote into a tool's blank, as it goes into the line; or why it cannot, in `wrong`.
struct Filled {
  std::string line, wrong;
};
constexpr const char* blank = "<folder>";
Filled filled_in(const std::string& line, const std::string& folder);

/// Which rows of `came` the page does not have: counted from 0.
std::vector<std::size_t> other_rows(const std::string& page, const std::string& came);

/// One row that somebody writes in.
struct Typing {
  std::string text;
  std::size_t caret = 0;
  bool takes(const Stroke& s); ///< whether it was for this row
  void set(std::string words) { text = std::move(words), caret = text.size(); }
};

/// What somebody has done, and knows by it.
struct Known {
  struct Did {
    std::string quest, title, know, at, tool; ///< `tool`: as it was taken, "tidy {what} = ..."
  };
  std::vector<Did> did;
  bool told_of_rooms = false;
  bool has(const std::string& quest) const;
  static Known read(const std::filesystem::path& file);
  std::string to_text() const;
};

} // namespace terminal
