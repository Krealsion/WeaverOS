#pragma once

// Phrases and keys, and the line each stands for. A row is `phrase = line`: `{word}` in the phrase
// takes one word, `{rest...}` the rest, and the line says them back where it names them. `key
// Ctrl+L = clear` does it for a key. Case and a closing ?, ! or . do not count, as in the MCP's
// aliases. The person's own rows are looked at first, then each tool's.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

class Aliases {
public:
  struct Row {
    std::string phrase, line, from; ///< `from`: the file's name
    bool key = false;
    std::vector<std::string> words; ///< the phrase's, small, for matching
    std::size_t begin = 0, end = 0; ///< where it stands in that file's text, without what is around it
    bool own = true;                ///< the person's, and no tool's
  };
  /// Whether two take the same things typed: alike but for what their places are called.
  static bool same_phrase(const Row& a, const Row& b);
  /// `{word}` and `{rest...}`, which take what is typed there.
  static bool takes_one(const std::string& word);
  static bool takes_rest(const std::string& word);

  /// Rows from the text of a file. A tool's row that takes a command's word is left out, and said.
  void add(const std::string& text, const std::string& from, bool tools);
  /// The person's file, then every file of the folder of the tools', by name.
  static Aliases read(const std::filesystem::path& own, const std::filesystem::path& tools);

  struct Fit {
    const Row* row = nullptr;
    std::string line;                 ///< with what the phrase took put in
    std::vector<const Row*> others;   ///< that claim the same phrase: then nothing is done
    std::string wrong;                ///< why what was typed cannot go through it
  };
  std::optional<Fit> fit(const std::string& typed) const;
  const Row* for_key(const std::string& key) const;

  const std::vector<Row>& rows() const { return _rows; }
  const std::vector<std::string>& complaints() const { return _complaints; }
  /// These, with one more of the person's; in the place of the one that takes the same.
  Aliases with(Row row) const;
  bool operator==(const Aliases& o) const;

private:
  std::vector<Row> _rows;
  std::vector<std::string> _complaints;
};

} // namespace terminal
