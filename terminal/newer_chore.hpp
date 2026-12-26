#pragma once

// A newer WeaverOS for who has it as it was handed out, with no Git, no Python and no compiler: this program asks GitHub itself, as `get`
// does for applications (core/places), and says what it found in the rows that kit/newer says (newer.hpp). What it fetches is the
// installer, which puts a newer WeaverOS into the place of one that runs (release/windows/weaveros.iss).

#include <string>

namespace terminal {

/// What there is, a row for each place. `only_whether`: a row alone where there is something newer, as for the word at the top.
int newer_look(bool only_whether);
/// The installer of that version, with that sum, fetched and run; both empty: whichever is the newest. What runs here goes on.
int newer_take(const std::string& version, const std::string& sum);

} // namespace terminal
