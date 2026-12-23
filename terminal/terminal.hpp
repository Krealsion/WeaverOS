#pragma once

// The terminal: what is typed, the row that says what it comes to, and what came of it. The person
// speaks in it as You, an ordinary guest of the session.

#include "aliases.hpp"
#include "editor.hpp"
#include "errand.hpp"
#include "line.hpp"
#include "link.hpp"
#include "window.hpp"

#include <zengine.hpp>

#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace terminal {

/// Where everything is, found once as the program starts.
struct Place {
  std::filesystem::path data;   ///< WeaverOS's folder for this person
  std::filesystem::path home;   ///< the session's
  std::filesystem::path source; ///< WeaverOS's own, where weaveros.py is
  std::filesystem::path told;   ///< for a check: what the window shows is written here too
  static inline bool unseen = false; ///< `--headless`: it has no window, and takes no hotkey
  static const Place& here();
  std::filesystem::path own() const { return data / "terminal"; }
};

/// What the person settled, in <data>/terminal/settings.json.
struct Settings {
  std::string name, prose_to, hotkey = "Ctrl+Alt+Space";
  bool asked_prose = false; ///< it was asked once who plain words go to
  std::string wrong;        ///< why the file could not be read; it is then left alone
  static Settings read(const std::filesystem::path& file);
  std::string write(const std::filesystem::path& file) const; ///< what went wrong, or nothing
};

class Terminal : public zen::GameState {
public:
  static zen::Window window();
  Terminal();
  void update(double dt) override;

private:
  /// An ask whose end is waited for.
  struct Asked {
    std::string label;
    const Command* command = nullptr;
    enum class Why { Person, Letters, Approvals } why = Why::Person;
  };
  enum class First { None, Name, ProseTo }; ///< a question of the first start, which the line answers

  void enter();
  void begin_link();
  void do_it(const Resolved& r);
  void do_here(const Resolved& r);
  void look_at_files();
  void look_at_arrivals();
  void look_at_errands();
  void ask_by_itself();
  void ended(const Arrival& a, const Asked& asked);
  Resolved resolved();
  void say(Said::By by, std::string who, std::string words);
  void put_right();
  void complete();
  void older(int by);
  void write_told();
  std::string first_question() const;

  Settings _settings;
  Aliases _aliases;
  std::unique_ptr<Panel> _panel;
  std::unique_ptr<Link> _link;
  std::string _text, _drafted;
  LineEditor* _line = nullptr;
  Scrollback* _back = nullptr;
  Resolved _row;          ///< what the row shows, and what Enter does
  bool _changed = false;  ///< it is not what it was, though the line is: Enter is only "I saw"
  int _updates = 0; ///< the first few alone
  bool _whole = false;    ///< the row is shown whole, however long
  std::vector<std::string> _offers;
  std::map<std::uint64_t, Asked> _asked;
  std::map<std::string, loom::Value> _answers;
  std::deque<std::string> _labels, _history;
  std::size_t _in_history = 0;
  int _next_label = 0;
  std::vector<std::unique_ptr<Errand>> _errands;
  Standing _stood;
  There _there;
  std::size_t _waiting = 0;
  double _looked = 1, _by_itself = 9;
  std::uint64_t _letters_ask = 0, _approvals_ask = 0;
  std::map<std::filesystem::path, std::filesystem::file_time_type> _stamps;
  First _first = First::None;
  std::string _told;
};

} // namespace terminal
