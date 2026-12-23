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
  std::string name, prose_to, hotkey = "Ctrl+Alt+backtick";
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

  // ---- for the first questions, on their card over it (welcome.hpp) ----
  /// They were answered: kept, let in, and the session started when none is up.
  void welcomed(const std::string& name, const std::string& prose_to);
  /// The agents the guests file lets in.
  std::vector<std::string> agents() const;
  bool session_is_up() const { return Link::session_runs(Place::here().home); }
  bool enter_counts() { return _panel->enter_counts(); }
  bool to_hide() { return _panel->to_hide(); }
  int times_up() const { return _panel->times_up(); }
  std::string card; ///< what the card says, for a check

private:
  /// An ask whose end is waited for.
  struct Asked {
    std::string label;
    const Command* command = nullptr;
    enum class Why { Person, Letters, Approvals, Own, Follow, Reader } why = Why::Person;
    std::vector<std::string> wake; ///< whom a letter is for
    bool prose = false;
  };
  /// Whether whom plain words go to could read them.
  struct Reader {
    bool known = false, let_in = false, here = false, held = false;
  };

  void enter();
  void begin_link();
  void do_it(const Resolved& r);
  void do_here(const Resolved& r);
  void look_at_files();
  void look_at_arrivals();
  void look_at_errands();
  void ask_by_itself();
  /// Into the person's own log: what they typed, what came of it, and letters to them.
  void keep_own(std::string words);
  void put_down_own();
  /// What came into the log that is followed.
  void follow_on();
  void run_kit(const std::string& what, const std::vector<std::string>& args);
  /// After what the kit is doing now.
  void then_kit(const std::string& what, std::vector<std::string> args);
  void set_name(const std::string& name);
  void ended(const Arrival& a, const Asked& asked);
  Resolved resolved();
  void say(Said::By by, std::string who, std::string words);
  void put_right();
  void complete();
  void older(int by);
  void write_told();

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
  double _looked = 1, _by_itself = 9, _followed = 0;
  struct Following {
    std::string of;
    std::int64_t next = 0;
  };
  std::optional<Following> _follow;
  std::deque<std::string> _own_waiting; ///< for that log, until the session is there and has said its shape
  bool _own_refused = false; ///< said once: this person's own log is not kept
  std::uint64_t _letters_ask = 0, _approvals_ask = 0, _follow_ask = 0;
  std::map<std::filesystem::path, std::filesystem::file_time_type> _stamps;
  bool _welcome = false; ///< the first questions are still to be asked
  Reader _reader;
  std::uint64_t _reader_ask = 0;
  bool _tell_reader = false; ///< a letter went: say whether it is read now
  struct Todo {
    std::string what;
    std::vector<std::string> args;
  };
  std::deque<Todo> _todo; ///< the kit's, one after the other
  std::string _told;
};

} // namespace terminal
