#pragma once

// Root: the host's own voice, for a person. It watches the bus, says things as the host, and decides
// what may run and what each may say. Its lines come through one pipe (root_pipe.hpp) from the window
// that Windows' own prompt let through, and from nowhere else: not from a guest, a piece, a program in a
// tab, an alias, or a line that was refused as somebody else.
//
// What a line will do is shown before it is done, and is done once: Enter names the row it was pressed
// on, that row is spent by it, and when what the line comes to has changed since, nothing is done. Rows
// live in this object alone, so none outlasts it.
//
// It closes when its window closes, when the pipe goes, when the session goes, and by itself after a time
// without a line. Everything asked of it, and who came to its door, is in `root.log`.

#include "root_pipe.hpp"

#include <line.hpp>
#include <zen/console/console.hpp>

#include <deque>
#include <memory>
#include <optional>
#include <string>

namespace living {

class Session;

/// What a line of root's comes to.
struct RootLine {
  enum class What { Nothing, Wrong, Help, Close, Who, Approvals, Watch, Why, Send, Ask, Allow, Deny, Lift, MaySay, MayNotSay };
  What what = What::Nothing;
  std::string name, rule;  ///< whom it is about, and which rule; for Why the number, for Watch whose
  loom::WeaveId target;
  std::optional<loom::Value> message;
  std::string does, faint; ///< the row under the line: all that Enter will do, and what was left out
  bool acts() const { return what != What::Nothing && what != What::Wrong; }
  /// Whether Enter would still do what the row said.
  bool same(const RootLine& o) const {
    return what == o.what && does == o.does && target == o.target && message.has_value() == o.message.has_value() &&
           (!message || terminal::shown(*message) == terminal::shown(*o.message));
  }
};

class Root {
public:
  struct Setup {
    std::string by;               ///< the person who asked
    unsigned least = RootPipe::high;
    double idle = 15 * 60, wait = 120; ///< seconds without a line, and for its window to come
    std::function<void()> wake;
  };
  Root(Session* s, Setup setup);
  ~Root();
  Root(const Root&) = delete;
  Root& operator=(const Root&) = delete;

  const std::string& by() const { return _setup.by; }
  const std::string& letters() const { return _letters; }
  const std::string& pipe() const { return _pipe.name(); }
  const std::string& trouble() const { return _pipe.trouble(); }
  bool open() const { return _console != nullptr && !_pipe.gone(); }
  /// Whether this one is root's own voice on the bus.
  bool speaks(loom::WeaveId id) const { return _console && _console->console_id() == id; }

  void turn();
  /// It is done with, and can be let go.
  bool over() const { return _over; }

private:
  /// Something it said, and what became of it.
  struct Said {
    int n = 0;
    std::string words;
    loom::Ticket ticket;
    std::uint64_t ask = 0;
    bool told = false; ///< whether it was delivered is said already
    std::string came;  ///< the end of it, in words
    std::optional<loom::Value> answer;
  };
  void heard(const std::string& message);
  RootLine meant(const std::string& line) const;
  RootLine spoken(const std::string& line) const;
  void enter(const std::string& id);
  void act(const RootLine& l, const std::string& typed);
  void follow();
  void watch();
  void close(const std::string& why);
  void log(const std::string& facts, bool trouble = false);
  void say(const char* kind, const std::string& words);
  std::string facts_of(const loom::Value& v) const;

  Session* _s;
  Setup _setup;
  std::string _letters;
  RootPipe _pipe;
  std::unique_ptr<loom::ConsoleEngine> _console;
  double _began = 0, _line_at = 0, _closing = 0;
  bool _over = false;
  std::string _typed;             ///< the line that is on its window now
  std::uint64_t _next_row = 1;
  std::optional<RootLine> _row;   ///< the row that is shown, until it is used
  std::string _row_id;
  std::deque<Said> _said;
  int _next_said = 1;
  std::string _watching;          ///< a name, "*" for all, or empty
  std::uint64_t _tapped = 0;      ///< how many of the bus's events were shown or passed over
};

} // namespace living
