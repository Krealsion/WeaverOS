#pragma once

// The word `alias`: a line of one's own under a name of one's own. `alias tidy = move garden back` puts one
// in, `alias` lists them, `alias tidy` shows one, `alias drop tidy` takes it out. What would come of it, or
// why it cannot be, is known before anything is written, and is the same for who types it at the line and
// for who takes one from a reward with a name of their own.

#include "line.hpp"

#include <filesystem>
#include <string>

namespace terminal {

struct AliasWish {
  enum class What { List, Show, Put, Drop } what = What::List;
  std::string name; ///< as it was typed: "tidy", "trace {n}", "key Ctrl+L"
  std::string line; ///< for Put
};

struct AliasPlan {
  AliasWish wish;         ///< its name as it will stand in the file
  std::string has;        ///< the line it has now; for Put: which goes when this comes
  std::string from;       ///< the file it stands in: the person's, or a tool's
  std::string does;       ///< what Enter does, in words; and what was found to be wrong, or a line that would do
  std::string then;       ///< what its line comes down to now, as the row under that line has it
  std::string wrong, right;
  bool near = false;      ///< `right` is the whole line that was meant, and Tab puts it in
  bool can() const { return wrong.empty(); }
};
/// Of the words after `alias`.
AliasPlan alias_of(const std::string& words, const Around& around);
/// Of a wish. For a reward: `planned({AliasWish::What::Put, name, line}, around)` at each letter of the name.
AliasPlan planned(AliasWish wish, const Around& around);

/// What the person's file is after it. Nothing else in it is another by a single byte: no row, no remark, no end of a line.
std::string with_it_done(const std::string& file, const AliasPlan& plan);
/// Does it: reads the file as it is at that moment, and writes it whole by `write`. What to say of it.
struct AliasDone {
  bool ok = false;
  std::string words;
};
AliasDone carry_out(const AliasPlan& plan, const std::filesystem::path& file, bool (*write)(const std::filesystem::path&, const std::string&));

/// What Enter does with such a line: `r` is what `resolve` made of it, and the file is written only for one that is put in or taken out.
AliasDone done_by(const Resolved& r, const Around& around, const std::filesystem::path& file, bool (*write)(const std::filesystem::path&, const std::string&));
/// Whether that line only looks.
bool only_looks_at_aliases(const Resolved& r);

/// All of them for `alias`, or one with what it comes down to, for `alias tidy`.
std::string said_of_aliases(const AliasPlan& plan, const Around& around);

} // namespace terminal
