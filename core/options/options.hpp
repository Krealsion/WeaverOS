#pragma once

// What the person set in `<data>/config.txt`, one row for each option, and what counts where they said nothing. The
// options, with their sentences, are in kit/options.json; kit/options.py does the same as this for what is Python, and
// kit/checks/options.py holds the two against each other.
//
//     const living::Options said = living::Options::read(data / "config.txt");
//     if (said.yes("sound")) ...
//
// A name that is not in the list does not compile. No program writes into the file once it is there: what a program
// notes for itself is kept elsewhere. Nothing that decides who may do what is an option (docs/options.md).

#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace living {

/// A row of kit/options.json, or of an application's own options.json.
struct Option {
  const char *name, *group, *kind, *value, *counts, *says, *on;
  double least, most;
  const char* one_of; ///< with `|` between them
};
struct Group {
  const char *id, *title;
};

/// The options that there are, of WeaverOS or of one application: what each is called and what it is for, what counts by itself,
/// and what may stand there.
struct OptionList {
  std::string of; ///< whose they are: an application's name, or nothing for WeaverOS's own
  std::vector<Group> groups;
  std::vector<Option> options;
  static const std::shared_ptr<const OptionList>& ours();
  std::size_t place_of(const std::string& name) const; ///< past the end: there is none
  /// "What you can set in garden." and "`config garden`", as its texts say them.
  std::string title() const { return of.empty() ? "WeaverOS" : of; }
  std::string word() const { return of.empty() ? "config" : "config " + of; }
  std::deque<std::string> words; ///< what the rows above point at, where they were read and not compiled
};
/// Why this value cannot be that option's, or nothing with `taken`: as it is written in the file.
std::string misfit(const Option& o, const std::string& value, std::string* taken);

} // namespace living

#include <options_list.hpp> // made from kit/options.json

namespace living {

/// One of the options, by its name, and of the kind that is asked for: looked up as this is compiled.
template <char Kind> // 'y': yes or no; 'n': a whole number; 'w': words, whatever they are
struct Named {
  std::size_t at = 0;
  consteval Named(const char* name) {
    while (std::string_view(list::options[at].name) != name) ++at; // past the end: there is no such option in kit/options.json
    const std::string_view kind = list::options[at].kind;
    if ((Kind == 'y') != (kind == "yes-no") || (Kind == 'n') != (kind == "whole")) throw "it is of another kind in kit/options.json";
  }
};

class Options {
public:
  /// Where a value comes from. The later goes before the earlier.
  enum class From { Itself, File, Environment, Switch };
  struct Value {
    std::string words;
    From from = From::Itself;
    int row = 0;       ///< of the file
    std::string where; ///< of a switch, when it is not one of this program's own
  };
  struct Said {
    int row = 0; ///< of the file; 0: it is not about a row
    std::string words;
  };

  /// `switches`: "letters=20" each, as `--set` was given them. A file that is not there, or cannot be read, sets nothing.
  static Options read(const std::filesystem::path& file, const std::vector<std::string>& switches = {});
  /// The same for an application, by its own list: nothing in the environment and no switch goes before its file.
  static Options read(std::shared_ptr<const OptionList> list, const std::filesystem::path& file);
  const OptionList& list() const { return *_list; }
  /// By its name, where that is known only as it runs: null when there is none.
  const Value* value(const std::string& name) const;

  bool yes(Named<'y'> o) const { return _values[o.at].words == "yes"; }
  std::int64_t whole(Named<'n'> o) const;
  const std::string& words(Named<'w'> o) const { return _values[o.at].words; }
  /// What a switch of another program settles: `where` says which, as in "--sound in session.args".
  void settle(Named<'y'> o, bool yes, std::string where) { _values[o.at] = {yes ? "yes" : "no", From::Switch, 0, std::move(where)}; }

  /// What is wrong, each with what was perhaps meant and what counts meanwhile.
  const std::vector<Said>& troubles() const { return _troubles; }
  /// What is not wrong, and perhaps not meant so: a value behind a #, one that stands there twice.
  const std::vector<Said>& hints() const { return _hints; }
  /// As a sentence: "config.txt, row 12: ...".
  std::string sentence(const Said& said) const;
  /// The options that are not in the file, not even behind a #: they came after it was made.
  std::vector<std::string> newer() const;
  const std::filesystem::path& file() const { return _file; }
  bool there() const { return _there; }

  /// All of it, or a group, or all about one, in rows for a person to read; `wrong`: with what is wrong.
  std::string shown(const std::string& what = {}, bool wrong = true) const;
  /// What is other now than it was: "letters is 20 now", with when that counts.
  std::vector<std::string> since(const Options& before) const;

  /// The file as it is made: every option with its sentence, behind a #, but for those in `set`.
  static std::string made(const std::map<std::string, std::string>& set = {}, const std::vector<std::string>& not_understood = {});
  static std::string made(const OptionList& list, const std::map<std::string, std::string>& set = {}, const std::vector<std::string>& not_understood = {});
  /// The same with all that this one sets, for a file that was made before there were some of them.
  std::string made_anew() const;

  const Value& value(std::size_t at) const { return _values[at]; }
  std::size_t place(const Value& v) const { return std::size_t(&v - _values.data()); } ///< of which option it is
  /// Whether that is one of them, or a group, as somebody types it.
  bool knows(const std::string& what) const;
  /// It has rows of a list that shows all of them, behind a #, and not only what somebody set.
  bool shows_all() const { return _shows_all; }
  /// The rows that say nothing here: an option that there is not, or a value that does not fit. By their number in the file.
  const std::vector<int>& strange() const { return _strange; }

  /// One is this from elsewhere, before the file has it.
  void settle(const std::string& name, std::string words, std::string where) {
    if (const std::size_t at = _list->place_of(name); at < _values.size()) _values[at] = {std::move(words), From::Switch, 0, std::move(where)};
  }

  // ---- an application's file, in which what is changed by hand is written down (session/settings.cpp) ----
  /// The file with one row otherwise, and all else in it as it was, also who wrote what beside it. No value: the row goes, or stands
  /// behind a # where all of them do, and what its maker meant counts. `remark` is said behind it, in place of the one before.
  static std::string with_row(const OptionList& list, const std::string& text, const std::string& name, const std::optional<std::string>& value, const std::string& remark = {});
  /// The same with these rows set aside, each with why: they are not lost, and count no more.
  static std::string set_aside(const std::string& text, const std::vector<std::pair<int, std::string>>& rows);
  /// Those that were set aside and mean something again, as when the version before came back: each is a row of its own once more,
  /// where none sets it meanwhile. `again`: their names.
  static std::string taken_back_in(const OptionList& list, const std::string& text, std::vector<std::string>* again);
  /// What is theirs of an application, to be handed on: a file of its own, that says of what it is. `these`: which of it; empty: all.
  std::string given(const std::string& as, const std::vector<std::string>& these) const;
  struct Given {
    std::string of; ///< the application; empty: it is no such file
    std::vector<std::pair<std::string, std::string>> rows;
  };
  static Given read_given(const std::string& text);
  /// How such a file begins that has only what was set.
  static std::string begun(const OptionList& list);

private:
  void take_file();
  void take(const std::string& bytes);
  void take_row(int row, const std::string& words);
  std::shared_ptr<const OptionList> _list = OptionList::ours();
  std::filesystem::path _file;
  bool _there = false;
  std::vector<Value> _values, _in; ///< what counts; and what the file says, also where something else goes before it
  std::vector<Said> _troubles, _hints;
  std::vector<bool> _in_file;
  std::vector<Said> _behind; ///< a # with another value than it has by itself, by the option's place
  std::vector<std::string> _not_understood;
  std::vector<int> _strange;
  bool _shows_all = false;
};

/// The file for a session at this home: beside it, when it is the `session` of a data folder. A home elsewhere, as one that
/// is tried out, has none, and nothing of the person's is taken there.
std::filesystem::path options_of_home(const std::filesystem::path& home);

} // namespace living
