#pragma once

// An application's own options: `options.json` among its files, in the form of WeaverOS's own (kit/options.json), and read by the
// same Options (options.hpp). What its maker meant stands in it, each with a name, a kind and what may stand there. What its person
// wants otherwise is a file of theirs as config.txt is, with a row for each that they changed.
//
//     {"options": [
//       {"name": "letters", "kind": "whole", "value": "14", "least": 10, "most": 40, "says": "How large the words are."},
//       {"name": "grass", "kind": "colour", "value": "#6fae5a"}]}
//
// The file is somebody else's. Whatever stands in it, an option that comes out of here has a plain name, a value that fits, and
// words without a sign that steers a screen; one that has not is left out, and said.

#include "options.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace living {

inline constexpr std::size_t most_app_options = 200;

/// `of`: the application's name. Never null: where nothing can be read there is nothing in it. `wrong`: a sentence for each.
std::shared_ptr<const OptionList> options_of_app(const std::string& of, std::string_view json, std::vector<std::string>* wrong);

} // namespace living
