#pragma once

// Where a look comes from: the themes that came with WeaverOS, which are in the program itself, and the person's own, each a
// file `themes/<name>.theme` in their folder. A name is found in that folder and nowhere else, however it is written.

#include "look.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace terminal {

/// The text of one that came with WeaverOS, by its name; empty: there is none of it.
std::string_view came_with(std::string_view name);
/// Their names, in the order in which they are listed.
const std::vector<std::string>& came_with();

/// One that can be had.
struct ThemeThere {
  std::string name;  ///< as it is typed: "ember"
  std::string title; ///< what it calls itself
  bool own = false;  ///< the person's
};

class Themes {
public:
  /// `folder`: the person's; it need not be there.
  explicit Themes(std::filesystem::path folder) : _folder(std::move(folder)) {}
  const std::filesystem::path& folder() const { return _folder; }

  /// All of them, those that came first; one of the person's takes the place of one that came by the same name.
  std::vector<ThemeThere> all() const;
  /// The file of the person's own that is meant by a name, whatever letters are large in it. Empty: there is none.
  std::filesystem::path file_of(const std::string& name) const;
  bool has(const std::string& name) const { return !came_with(name).empty() || !file_of(name).empty(); }

  struct Read {
    Look look;
    std::vector<std::string> troubles; ///< each a sentence: "mine.theme, row 5: ..."
    std::vector<std::filesystem::path> from; ///< the files of the person's that it was read from
    bool there = false;
  };
  /// Reads one. What is missing in it, or cannot be read, is as in `dark`; so is all of it when there is no such theme.
  Read read(const std::string& name) const;
  /// The same with other colours for some names, as one place may have them: what the theme works out from one of these goes by it.
  Look with_own(const std::string& name, const std::vector<std::pair<std::string, std::string>>& colours) const;

  /// When these were written, and how large they are: other words when somebody saved one of them.
  static std::string stamps_of(const std::vector<std::filesystem::path>& files);

  /// The text for a new one: every name with what it is for, and what it is in `like`.
  std::string fresh(const std::string& title, const std::string& like) const;

  /// What one says for a name in its own file, as it is written there; empty: nothing.
  std::string said(const std::string& theme, const std::string& name) const;
  /// The text of one, as its file has it, with this said for a name: in the row where it stands, or in one more. Whatever stands
  /// beside it stays. An empty value takes the row out.
  static std::string with(std::string text, const std::string& name, const std::string& value);
  /// The text of the person's own by that name.
  std::string text(const std::string& theme) const;
  /// A name that none has yet: "dark-mine", or "dark-mine-2".
  std::string free_name(const std::string& like) const;

  /// Whether a theme may be called so: it is a file's name on every system, and no word that `theme` has for itself.
  static std::string wrong_name(const std::string& name);

private:
  std::filesystem::path _folder;
};

/// Where the person's are (terminal.cpp).
std::filesystem::path themes_folder();

} // namespace terminal
