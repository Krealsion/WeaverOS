#pragma once

// What of all that an application kept is missing once another build of it has taken that up. A Zengine application keeps a tree of names, and finds
// each of them again by its name alone: what is called otherwise in the newer build is left out as it is read, and gone with the next time that it is
// put down. Nobody inside notices. From outside it can be seen, as both trees have their names (core/apps/copies.hpp has what goes before this).
//
// It says little rather than too much. Not seen are: a number that means something else now; what was as empty as if it had never been there,
// which nobody misses; and what stands beside it under a new name with the very same value. Its maker took it along then, or it is so by chance.

#include <zengine/kept.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace living::apps {

/// The tree in the bytes that the session puts down (`held/<name>.held`); nothing for what is no Zengine application.
std::optional<zen::Kept> tree_in(std::string_view held);

inline constexpr const char* all_of_it = "anything";

enum class Between {
  nothing, ///< `is` is what the other build made of `was`, before it took a step: whatever is other is its doing
  use,     ///< `was` is from some time ago, and somebody has used it since: what they emptied or closed is not missing
};
/// What stood in `was` and has no place in `is`, each in words: "`count`", "`title` in `things`", "the page `Rules`". The words are names that a
/// maker gave, and never a value. Where the one has nothing at all of the other, as it is another program, there is `all_of_it` and nothing else.
std::vector<std::string> missing(const zen::Kept& was, const zen::Kept& is, Between between);
/// Whether one state is called the same in both, so that the one takes up what the other kept in it.
bool one_state_is_the_same(const zen::Kept& was, const zen::Kept& is);
/// Whether `is` is another program than `was`, and no newer version of it. What somebody set hangs on that: it is of a program, and of no version.
/// What is held against one another are the names that a maker gave, of three sorts: what its states are called, what they keep, and what can be
/// set of it. It is another program only where all three say so: no state is called the same, and of what it kept, and of what could be set, less than
/// half is there. So one whose maker called the state otherwise is a newer version, and so is one that was written anew and can be set as before.
/// It errs towards the same: two programs that call their state alike cannot be told apart, nor where `was` does not say what could be set of it.
/// `can_be_set`: of `is`, by its options.json, as it may have begun on a page that has none of it.
bool another_program(const zen::Kept& was, const zen::Kept& is, const std::vector<std::string>& can_be_set);
/// "`count`, `title` in `things` and 3 more"
std::string in_a_row(const std::vector<std::string>& names);

} // namespace living::apps
