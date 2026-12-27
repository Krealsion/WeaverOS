#pragma once

// What `update` finds: a newer WeaverOS in each place that it may come from, as kit/newer says it, a row of JSON for each. No window is
// in here and no place is asked; the page is newer_place.cpp.

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace terminal {

struct Newer {
  enum class State {
    Newer,  ///< there is something to have
    Same,   ///< it is here already
    None,   ///< nothing lies there
    Trouble, ///< it could not be looked at
    Back,   ///< the step before
    Here    ///< what this WeaverOS is itself
  };
  State state = State::None;
  std::string place;   ///< "agent", "web", "folder" or "back", and "here"
  std::string name;    ///< whose or what it is, for a person: "Vision", "GitHub"
  std::string commit;  ///< what is shown, and so the one that is taken
  std::string version; ///< where it is another than here
  std::string branch;  ///< of what is here
  std::string words;   ///< how it is, where nothing is new in it; of what is here: the line by which the web would be a place, too, where it is none
  std::string why_not; ///< it cannot go in as things are; empty: it can
  std::string whose;   ///< what there is to say of the account that has its page now: another's than WeaverOS's own, or that this is not known
  std::int64_t at = 0;
  int commits = 0;
  struct Said {
    bool head = false;
    std::string words;
    std::string whole = {}; ///< the sentence that begins with these; empty: that is all of it
  };
  std::vector<Said> all; ///< what is new in it, each a sentence of somebody's
};

/// A row of it, or nothing.
std::optional<Newer> newer_of(const std::string& row);
/// What can be had first, the newest of it before all; then what is not to be had; and the way back at the end.
void put_in_order(std::vector<Newer>& all);
/// What is new in it, in one row of at most so many letters, whole sentences only.
std::string in_short(const Newer& n, std::size_t most);
/// What is new in all versions that come later than the one here, out of CHANGELOG.md (kit/newer/changes.py says how that is written): by
/// what kind of change it is, and each by its words in bold and whole.
std::vector<Newer::Said> changes_since(const std::string& page, const std::function<bool(const std::string&)>& later);
/// The place that somebody means by the words behind `update from`, or empty. `agent`: what their agent is called.
std::string place_meant(const std::string& words, const std::string& agent);

} // namespace terminal
