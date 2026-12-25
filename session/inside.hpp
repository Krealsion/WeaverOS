#pragma once

// What an application keeps, as a person can read it and write it: names, kinds and values out of the tree that it says of
// itself (live.cpp). All of that tree is somebody else's words. Nothing here asks a session, so a test can lie to it.

#include "living.hpp"

#include <zengine/kept.hpp>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace living::inside {

inline constexpr std::size_t most_fields = 400, most_items = 50, most_limits = 200, most_names = 100;
inline constexpr int most_deep = 12;

/// Somebody else's words, on one line and with nothing in them that an eye would miss.
std::string one_line(const std::string& words, std::size_t most);
/// "whole number", "number", "yes or no", "words", "colour", "list", "group" or "nothing".
const char* kind_of(const zen::Kept& v);

/// What its maker said that a value may be, by Zengine's `may(...)`. The application holds to it by itself; here it is read, so
/// that a person is told what would fit before they try.
struct Limits {
  std::vector<std::string> names; ///< of a whole number, counted from 0; or the words that it may be
  bool between = false, read = false;
  double low = 0, high = 0;
};
/// Of the value at this path, among what its state keeps; nothing where nothing was said.
std::optional<Limits> limits_of(const zen::Kept& state, const std::string& path);

/// As a person writes it, so that it can be written again: a number whole, and not rounded as it is shown elsewhere.
std::string written(const zen::Kept& v);
/// The same for reading: "Poppy (3)" where the number has a name, short, and on one line.
std::string named(const zen::Kept& v, const std::optional<Limits>& may = {});
/// What somebody wrote, as a value of the kind that stands there and within its limits; or nothing, and why.
std::optional<zen::Kept> read_as(const zen::Kept& is, const std::string& words, const std::optional<Limits>& may, std::string* why);
/// Whether the one is what the other was to be: a number that the application keeps with fewer digits is.
bool as_asked(const zen::Kept& is, const zen::Kept& asked);

/// Where a field is in the whole tree: the state that it is in, and its path there. `watered` is one of the state on top, which is
/// the one that runs; `under 0/x` is one of a state that lies under it.
struct Where {
  std::size_t state = 0;
  std::string path;
  std::string whole() const { return "states/" + std::to_string(state) + "/kept/" + path; }
};
std::optional<Where> where_is(const zen::Kept& all, const std::string& path);
std::optional<Limits> limits_at(const zen::Kept& all, const Where& at);

/// All the fields of it, the state that runs first. What stands in them only for a person.
struct Fields {
  std::vector<msg::LiveField> all;
  bool more = false;
};
Fields fields_of(const zen::Kept& all, bool person, const std::function<std::string(const std::string& path)>& by);

} // namespace living::inside
