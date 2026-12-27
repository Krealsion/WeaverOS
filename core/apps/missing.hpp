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
/// "`count`, `title` in `things` and 3 more"
std::string in_a_row(const std::vector<std::string>& names);

} // namespace living::apps
