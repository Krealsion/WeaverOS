#pragma once

// One value of a running application under a person's hand: what it is a step further, and how far it goes when it is dragged.
// It knows no session and no window, so whoever builds a view of settings can use it as it is.

#include <optional>
#include <string>
#include <vector>

namespace terminal {

struct LiveValue {
  std::string path, name, kind, value;
  int deep = 0;
  bool fixed = false; ///< not to be changed here, and `why`
  std::string why, by;
  std::vector<std::string> names; ///< of a whole number, counted from 0; or the words that fit
  std::optional<double> low, high;

  bool number() const { return kind == "whole number" || kind == "number"; }
  bool yes_or_no() const { return kind == "yes or no"; }
  bool group() const { return kind == "list" || kind == "group"; }
  bool head() const { return path.empty(); }
  /// It goes on by a key or a drag: a number, one of several, yes or no.
  bool goes() const { return !fixed && (number() || yes_or_no() || !names.empty()); }
};

/// Its words for a person: "Poppy" for a 3 that is called so.
std::string shown_as(const LiveValue& v, const std::string& value);
/// The value so many steps on, within what it may be; as it was where it does not go on. A whole number goes by one, another by
/// about a hundredth of what it is, so that one hand does for 0.02 and for 4000.
std::string further(const LiveValue& v, const std::string& from, long long steps);
/// The value when it has been dragged so many letters to the right.
std::string dragged(const LiveValue& v, const std::string& from, double letters);

} // namespace terminal
