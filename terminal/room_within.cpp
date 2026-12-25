#include "alias_word.hpp"
#include "aliases.hpp"
#include "line.hpp"
#include "line_words.hpp"
#include "link.hpp"
#include "place.hpp"
#include "room.hpp"
#include "room_fence.hpp"
#include "room_git.hpp"
#include "room_same.hpp"

#include <living.hpp>
#include <names.hpp>
#include <small.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>

// The half of a practice room that is in the fence. One line after another is run as at the person's prompt, and what the
// terminal would show of it is told. While one runs, what the session asks is heard, and what is to stop it.

namespace terminal {

namespace {
namespace fs = std::filesystem;
using living::utf8;
using zen::Kept;
using Clock = std::chrono::steady_clock;
using Texts = std::vector<std::string>;

constexpr std::size_t most_files = 2000, most_shown = 400;

std::string text_at(const Kept& in, const char* name) {
  const Kept* v = in.find(name);
  return v && v->as_text() ? *v->as_text() : std::string{};
}
Kept list_of(const Texts& rows) { return Kept::List(rows.begin(), rows.end()); }
Texts rows_of(const std::string& words) {
  Texts out;
  std::istringstream in(words);
  for (std::string row; std::getline(in, row);) out.push_back(row);
  while (!out.empty() && out.back().empty()) out.pop_back();
  return out;
}
std::string slashes(std::string s) { return std::ranges::replace(s, '\\', '/'), s; }

/// The words that look and change nothing: only these are asked to see whether a goal is reached.
bool only_looks(const Resolved& r) {
  static const std::set<std::string> words{"apps", "status", "who", "approvals", "approvals list", "notes", "read", "log", "log find", "log show", "store-get", "store-keys"};
  return only_looks_at_aliases(r) || (r.command && r.kind == Resolved::Kind::Ask && words.contains(r.command->word));
}

class Within {
public:
  Within() : _files(fs::current_path()), _in(_files.parent_path()) {
    std::thread([this] {
      for (std::string row; std::getline(std::cin, row);) {
        std::lock_guard lock(_m);
        if (auto one = Kept::from_text(row)) _rows.push_back(std::move(*one));
      }
      std::_Exit(0); // who made the room is gone
    }).detach();
  }

  int work() {
    for (;;) {
      if (auto row = next()) do_row(*row);
      else rest();
    }
  }

private:
  struct Came {
    bool ok = false;
    Texts rows;
    std::string not_here; ///< why it cannot be run in a room at all
  };
  using Tree = std::map<std::string, std::pair<std::uintmax_t, fs::file_time_type>>;

  std::optional<Kept> next() {
    std::lock_guard lock(_m);
    if (_rows.empty()) return std::nullopt;
    Kept out = std::move(_rows.front());
    return _rows.pop_front(), std::optional(std::move(out));
  }
  /// The first row that says this word, wherever it stands: what is to stop a line does not wait for its end.
  std::optional<Kept> next(const char* word) {
    std::lock_guard lock(_m);
    const auto at = std::ranges::find_if(_rows, [&](const Kept& r) { return r.find(word) != nullptr && !r.find("run"); }); // a line may bring its answers
    if (at == _rows.end()) return std::nullopt;
    Kept out = std::move(*at);
    return _rows.erase(at), std::optional(std::move(out));
  }
  void say(const Kept& row) { std::printf("%s\n", practice::one_row(row).c_str()), std::fflush(stdout); }

  // ---- what is in the room ----

  /// Every file and folder, by its way from the room's folder. A link is one of them, and not followed.
  Tree tree() const {
    Tree out;
    std::error_code bad;
    for (fs::recursive_directory_iterator at(_files, fs::directory_options::skip_permission_denied, bad), end; !bad && at != end && out.size() < most_files; at.increment(bad)) {
      std::error_code none;
      const std::string name = slashes(utf8(at->path().lexically_relative(_files)));
      if (name == ".git") { at.disable_recursion_pending(); continue; } // git's own, and nothing for a person to look at
      if (at->is_directory(none)) out[name + "/"] = {};
      else out[name] = {at->file_size(none), at->last_write_time(none)};
    }
    return out;
  }
  static Kept changes(const Tree& was, const Tree& is) {
    Kept::List out;
    for (const auto& [name, what] : is)
      if (const auto old = was.find(name); old == was.end()) out.push_back(Kept::List{name, "new"});
      else if (old->second != what) out.push_back(Kept::List{name, "changed"});
    for (const auto& [name, what] : was)
      if (!is.contains(name)) out.push_back(Kept::List{name, "gone"});
    return out;
  }
  static Kept all_of(const Tree& is) {
    Kept::List out;
    for (const auto& [name, what] : is) out.push_back(Kept::List{name, "there"});
    return out;
  }
  fs::path at(const std::string& named) const { return _files / living::path_of(named); }

  /// The room's folder as {room}, however it is written, and its session's home as {home}.
  std::string named(std::string row) const {
    for (const auto& [where, as] : {std::pair{_files, "{room}"}, std::pair{_in / "home", "{home}"}})
      for (const std::string& form : {utf8(where), slashes(utf8(where))}) {
        const std::string low = small(row), find = small(form);
        std::string out;
        std::size_t from = 0;
        for (std::size_t k; (k = low.find(find, from)) != std::string::npos; from = k + find.size()) out += row.substr(from, k - from) + as;
        row = out + row.substr(from);
      }
    return row;
  }

  // ---- a line ----

  Around around() {
    Around a;
    a.aliases = &_aliases;
    a.standing = _link ? _link->standing() : Standing{false, "", "this room has no session", 0};
    a.prose_wrong = "that is no word of WeaverOS's, and nobody is here to read a sentence", a.prose_right = "`hint` has a hint";
    a.folder = _files;
    a.find = [](const std::string& command) { return Found{start_of(living::path_of(command), {}), {}, {}}; }; // whatever it is, it is not run
    a.desk = [] { return Found{{}, "there is no desk in a practice room", {}}; };
    a.installed = [this](const std::string& name) {
      std::error_code none;
      return fs::exists(_in / "home" / "apps" / living::path_of(name) / "app.json", none);
    };
    a.offered = [](const std::string&) { return false; };
    if (_link) {
      a.shape = [this](const std::string& n, std::uint32_t v) { return _link->shape(n, v); };
      a.no_such_shape = [this](const std::string& n, std::uint32_t v) { return _link->no_such_shape(n, v); };
    }
    a.answer = [this](const std::string& label) {
      const auto found = _answers.find(label);
      return found == _answers.end() ? nullptr : &found->second;
    };
    return a;
  }

  /// Why a line that would do something at the person's own prompt does nothing in here.
  static std::string not_here(const Resolved& r) {
    if (r.kind == Resolved::Kind::Local && r.command->word == "shell") return "that is for a shell, and there is none in a practice room yet";
    if (r.kind == Resolved::Kind::Program) return "a program is not run in a practice room yet";
    if (r.kind == Resolved::Kind::Local && !r.command->word.starts_with("alias")) return "`" + r.command->word + "` is done by the window itself, and a practice room has none";
    return {};
  }
  /// What the row under the line says at the person's own prompt, of this session and these words. Nothing is done.
  Kept means(const std::string& line, bool of_git) {
    const auto out = [&](const std::string& does, const std::string& faint, bool acts) {
      return Kept::Map{{"means", line}, {"does", named(does)}, {"faint", named(faint)}, {"acts", acts}};
    };
    if (of_git) return out("a line for a shell: Git does it, in the room's folder", "", true);
    Resolved r;
    const auto end = Clock::now() + std::chrono::seconds(3);
    for (r = resolve(line, around()); r.kind == Resolved::Kind::Waiting && Clock::now() < end; r = resolve(line, around())) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    if (const std::string no = not_here(r); !no.empty()) return out(no, "", false);
    const Row row = terminal::row_of(r);
    return out(row.does, row.faint, r.acts());
  }

  /// Runs it as Enter does. `hidden`: for a goal, so only what looks, and nothing is remembered of it.
  Came run(const std::string& line, double seconds, bool hidden = false) {
    Came out;
    const auto end = Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(seconds));
    Clock::duration thought{}; // what the person took to answer is none of the line's
    const auto late = [&] { return Clock::now() > end + thought; };
    Resolved r;
    for (r = resolve(line, around()); r.kind == Resolved::Kind::Waiting && !late(); r = resolve(line, around())) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    using Kind = Resolved::Kind;
    if (hidden && !only_looks(r)) return out.not_here = "a goal is looked for with a line that only looks, and `" + line + "` does more", out;
    if (r.kind == Kind::Nothing) return out.ok = true, out;
    if (r.kind == Kind::Wrong || r.kind == Kind::Near || r.kind == Kind::Waiting) {
      const Row row = terminal::row_of(r);
      for (const std::string& words : {row.does, row.faint})
        if (!words.empty()) out.rows.push_back(named(words));
      return out;
    }
    if (out.not_here = not_here(r); !out.not_here.empty()) return out;
    if (r.kind == Kind::Local) { // their file is one of the room's: nobody's own aliases are here
      const fs::path file = _in / "data" / "terminal" / "aliases.txt";
      const AliasDone done = done_by(r, around(), file, &write_whole);
      _aliases = Aliases::read(file, {});
      for (const std::string& row : rows_of(done.words)) out.rows.push_back(named(row));
      return out.ok = done.ok, out;
    }

    const auto add = [&](const std::string& words) {
      for (const std::string& row : rows_of(words)) out.rows.push_back(named(row));
    };
    (void)_link->take();
    _denied = false;
    std::string label = hidden ? "" : "r" + std::to_string(++_labels);
    std::set<std::uint64_t> open{r.kind == Kind::Ask ? _link->ask(r.to, *r.message, r.seconds) : _link->send(r.to, *r.message)};
    std::vector<std::string> awaited;
    // A question is heard once the session has answered `look`, asked after the question was seen: then all that it
    // had to say before is here, and it knows who waits. Sooner, what comes of a yes would be told in other words.
    std::uint64_t look = 0;
    bool sure = false;
    const Command* shown_as = r.command;
    out.ok = true;
    while (!open.empty() || !awaited.empty()) {
      if (!awaited.empty())
        if (const auto shape = _link->shape("living.AwaitApproval", 1)) {
          for (const std::string& name : std::exchange(awaited, {})) {
            loom::Value v(shape);
            v.set("name", loom::Cell::text(name));
            open.insert(_link->ask({"living.desk"}, v, 900));
          }
          look = 0, sure = false;
          shown_as = command_named("approvals wait");
        }
      for (const Arrival& a : _link->take()) {
        using Is = Arrival::Kind;
        if (a.kind == Is::Word) {
          if (!hidden && a.value && a.value->schema().name() == "living.OnItsWay") add(a.value->get("words")->as_text());
          continue;
        }
        if (look && a.ask == look) look = 0, sure = true;
        if (open.erase(a.ask) == 0) continue;
        // As the terminal does (Terminal::ended), and in its words.
        if (a.kind == Is::Answer) {
          std::string words;
          for (const std::string& l : shown_as && shown_as->show && a.value->schema().name() != "zen.Result" ? shown_as->show(*a.value) : shown(*a.value)) words += l + "\n";
          static constexpr std::string_view waits = " `approvals wait ", hears = "` hears the answer";
          if (const std::size_t k = words.find(waits); k != std::string::npos && k > 0 && words[k - 1] == '.')
            if (const std::size_t from = k + waits.size(), to = words.find(hears, from); to != std::string::npos) {
              awaited.push_back(words.substr(from, to - from));
              const int more = words[to + hears.size()] == ';';
              words.erase(k - more, to + hears.size() - k + more);
            }
          if (const loom::Cell* ok = a.value->get("ok"); ok && ok->is(loom::Kind::Bool) && !ok->as_bool()) out.ok = false;
          if (!hidden) _answers.insert_or_assign(label, *a.value);
          add(words);
        } else if (a.kind == Is::Done) {
          add(a.words);
        } else if (const std::size_t to = a.words.find("' waits for the person's decision"); a.kind == Is::Refused && a.words.starts_with("'") && to != std::string::npos) {
          awaited.push_back(a.words.substr(1, to - 1));
          add(a.words.substr(0, a.words.find("; `approvals wait")));
        } else {
          out.ok = false;
          add(a.kind == Is::Refused ? "refused: " + a.words : "NOT KNOWN whether it was done: " + a.words + ". See `status` or `log` before doing it again.");
        }
      }
      if (open.empty() && awaited.empty()) break;
      if (awaited.empty() && !_asking && question_waits()) {
        if (std::exchange(sure, false)) hear_question();
        else if (const auto shape = look ? nullptr : _link->shape("living.LookApprovals", 1)) look = _link->ask({"living.desk"}, loom::Value(shape));
      }
      if (_asking) {
        const auto from = Clock::now();
        if (!answered()) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        thought += Clock::now() - from;
      }
      if (next("stop")) return out.ok = false, out.rows.push_back("(stopped)"), out;
      if (late()) return out.ok = false, out.rows.push_back(std::format("(it was not done after {:g} seconds)", seconds)), out;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    out.ok = out.ok && !_denied;
    return out;
  }

  /// A shell's line that is one of git: run without a shell, which would not start in here.
  Came run_git(const std::string& line, double seconds) {
    Came out;
    std::string why;
    const std::vector<std::string> words = practice::words_of_shell(line, &why);
    if (!why.empty()) return out.rows.push_back(why), out;
    const practice::Said said = practice::git(_git, words, _files, seconds);
    out.ok = said.ok;
    if (!said.words.empty())
      for (const std::string& row : rows_of(said.words)) out.rows.push_back(named(row));
    return out;
  }

  /// As one does it in Explorer, and nobody is told: into `to` where that is a folder, and else it is called that.
  Came drag(const std::string& what, const std::string& to) {
    std::error_code bad, none;
    const fs::path from = at(what).lexically_normal();
    fs::path goal = at(to).lexically_normal();
    if (!goal.has_filename()) goal = goal.parent_path();
    const fs::path name = from.has_filename() ? from.filename() : from.parent_path().filename();
    if (fs::is_directory(goal, none)) goal /= name;
    if (what.empty() || to.empty() || !fs::exists(from, none)) return {false, {"there is no '" + what + "' in the room to drag, or nowhere to drag it to"}, {}};
    if (fs::exists(goal, none)) return {false, {"there is a '" + slashes(utf8(goal.lexically_relative(_files))) + "' already"}, {}};
    fs::rename(from.has_filename() ? from : from.parent_path(), goal, bad);
    return bad ? Came{false, {"it stays where it is: " + bad.message()}, {}} : Came{true, {}, {}};
  }

  // ---- "may it run?" ----

  bool question_waits() const {
    std::ifstream in(_in / "answers.asked", std::ios::binary);
    std::string row;
    return in.seekg(_asked_to) && std::getline(in, row) && !in.eof();
  }
  /// What the session has asked since the last look is told, and answered at once where that was said before.
  void hear_question() {
    std::ifstream in(_in / "answers.asked", std::ios::binary);
    in.seekg(_asked_to);
    std::string row;
    if (_asking || !in || !std::getline(in, row) || in.eof()) return; // until it is written whole
    _asked_to = in.tellg();
    const std::size_t space = row.find(' ');
    _asking = Question{row.substr(0, space), space == std::string::npos ? "" : row.substr(space + 1)};
    // Its first look, with the names of its two buttons, and then more; or the whole at once.
    std::string says;
    if (const auto all = living::read_file(_in / "answers.question")) says = *all;
    std::erase(says, '\r');
    Kept::List buttons;
    const std::size_t yes = says.find("\n\n["), more = says.find("]\n\nMore about it:\n\n");
    if (_asking->first = yes != std::string::npos && more != std::string::npos && yes < more; _asking->first) {
      const std::string both = says.substr(yes + 3, more - yes - 3);
      const std::size_t between = both.find("]\n[");
      buttons = {Kept::List{"yes", both.substr(0, between)}, Kept::List{"no", between == std::string::npos ? "" : both.substr(between + 3)}};
      _asking->says = {rows_of(says.substr(0, yes)), rows_of(says.substr(more + 20))};
    } else buttons = {Kept::List{"yes", "Allow this build"}, Kept::List{"no", "Deny"}}, _asking->says = {rows_of(says), {}};
    for (Texts* rows : {&_asking->says.first, &_asking->says.second})
      for (std::string& each : *rows) each = named(each);
    Kept row_out = Kept::Map{{"asks", Kept::Map{{"about", _asking->name}, {"says", list_of(_asking->says.first)}, {"more", list_of(_asking->says.second)}, {"buttons", std::move(buttons)}}}};
    if (_n) row_out["n"] = *_n;
    if (_allow_all) _allowed.push_back(_asking->name), answer(true);
    else if (!_ready.empty()) {
      const bool is = _ready.front() == "yes";
      _ready.pop_front();
      row_out["answered"] = is ? "yes" : "no";
      say(row_out), answer(is);
    } else say(row_out);
  }
  void answer(bool yes) {
    std::ofstream(_in / "answers", std::ios::binary | std::ios::app) << _asking->id << ' ' << (yes ? "allow" : _asking->first ? "no" : "deny") << '\n';
    _asking.reset(), _denied |= !yes;
  }
  bool answered() {
    const auto row = next("answer");
    if (!row) return false;
    const std::string said = text_at(*row, "answer");
    if (said != "yes" && said != "no") return say(Kept::Map{{"not", "an answer is \"yes\" or \"no\""}}), false;
    return answer(said == "yes"), true;
  }

  // ---- the goal ----

  /// What is so now, one for each thing that has to be.
  Kept::List judged() {
    Kept::List out;
    for (const Kept& one : _done) {
      std::error_code none;
      bool is = false;
      if (const auto so = _git.empty() ? std::nullopt : practice::is_so(one, _git, _files, _began)) is = *so;
      else if (const std::string there = text_at(one, "there"); !there.empty()) is = fs::exists(at(there), none);
      else if (const std::string gone = text_at(one, "gone"); !gone.empty()) is = !fs::exists(fs::symlink_status(at(gone), none));
      else if (const std::string file = text_at(one, "file"); !file.empty()) {
        const auto said = living::read_file(at(file));
        is = said && said->find(text_at(one, "has")) != std::string::npos;
      } else if (const std::string line = text_at(one, "says"); !line.empty()) {
        std::string all;
        const Came came = run(line, 10, true);
        for (const std::string& row : came.rows) all += row + "\n";
        is = came.ok && slashes(all).find(slashes(text_at(one, "has"))) != std::string::npos;
        if (!came.not_here.empty()) _wrong_goal = came.not_here;
      } else _wrong_goal = "a goal is `there`, `gone`, `file` or `says`";
      out.push_back(is);
    }
    return out;
  }
  Kept goal() {
    _judged = judged();
    const bool all = !_judged.empty() && std::ranges::all_of(_judged, [](const Kept& k) { return *k.as_bool(); });
    return Kept::Map{{"done", all}, {"of", _judged}};
  }

  // ---- rows ----

  void do_row(const Kept& row) {
    if (const Kept* begin_with = row.find("begin")) return begin(*begin_with);
    if (!row.find("run") && (row.find("stop") || row.find("answer"))) {
      if (_asking && row.find("answer") && (text_at(row, "answer") == "yes" || text_at(row, "answer") == "no")) return answer(text_at(row, "answer") == "yes");
      return say(Kept::Map{{"not", row.find("stop") ? "nothing runs" : "nothing is asked"}});
    }
    if (row.find("files")) return say(Kept::Map{{"files", all_of(tree())}});
    if (row.find("look")) return look(row);
    if (row.find("means")) return say(means(text_at(row, "means"), !text_at(row, "at").empty() && !_git.empty() && practice::begins_with_git(text_at(row, "means"))));
    if (!row.find("run") && !row.find("drag")) return say(Kept::Map{{"not", "a room does not know this row"}});

    const bool of_git = !text_at(row, "at").empty() && !_git.empty() && practice::begins_with_git(text_at(row, "run"));
    if (!text_at(row, "at").empty() && !of_git) {
      Kept out = Kept::Map{{"not", "only WeaverOS's own lines are run in a practice room so far, and none of a shell's"}};
      if (const Kept* which = row.find("n")) out["n"] = *which;
      return say(out);
    }
    const Kept *n = row.find("n"), *seconds = row.find("seconds"), *answers = row.find("answer") ? row.find("answer") : row.find("answers");
    _n = n ? std::optional(*n) : std::nullopt;
    _ready.clear();
    if (answers && answers->as_text()) _ready.push_back(*answers->as_text());
    if (answers && answers->list())
      for (const Kept& each : *answers->list())
        if (each.as_text()) _ready.push_back(*each.as_text());
    const Tree was = tree();
    const auto began = Clock::now();
    const double most = seconds && seconds->as_number() ? std::clamp(*seconds->as_number(), 0.1, 900.0) : 20;
    const Came came = row.find("drag") ? drag(text_at(row, "drag"), text_at(row, "to")) : of_git ? run_git(text_at(row, "run"), most) : run(text_at(row, "run"), most);
    Kept out = Kept::Map{};
    if (_n) out["n"] = *_n;
    if (!came.not_here.empty()) out["not"] = came.not_here;
    else {
      out["ok"] = came.ok, out["came"] = list_of(came.rows), out["same"] = list_of(same_of(came.rows, _differs));
      out["seconds"] = std::round(std::chrono::duration<double>(Clock::now() - began).count() * 100) / 100;
      _tree = tree(), out["files"] = changes(was, _tree);
      if (!_done.empty()) out["goal"] = goal();
    }
    _n.reset(), _ready.clear();
    say(out);
  }

  void begin(const Kept& with) {
    if (const Kept* done = with.find("done"); done && done->list()) _done = *done->list();
    _differs = what_differs(text_at(with, "book"));
    if (const std::string git = text_at(with, "git"); !git.empty()) {
      _git = living::path_of(git);
      _began = practice::git(_git, {"rev-parse", "HEAD"}, _files).words;
    }
    const auto wrong = [&](const std::string& why) { say(Kept::Map{{"not", why}}); };
    if (const Kept* session = with.find("session"); session && session->as_bool().value_or(false)) {
      _link = std::make_unique<Link>(Link::Setup{_in / "home", practice::person, 500, {}});
      const auto end = Clock::now() + std::chrono::seconds(30);
      while (!_link->standing().connected && Clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(5));
      if (!_link->standing().connected) {
        const auto said = living::read_file(_in / "session.out");
        const Texts rows = said ? rows_of(*said) : Texts{};
        return wrong("the session of this room did not come up: " + _link->standing().words + (rows.empty() ? "" : ". It says: " + named(rows.back())));
      }
    }
    Kept::List before;
    if (const Kept* lines = with.find("before"); lines && lines->list())
      for (const Kept& line : *lines->list()) {
        if (!line.as_text()) continue;
        std::string typed = *line.as_text();
        if (const std::size_t k = typed.find("{room}/"); k != std::string::npos) typed.erase(k, 7); // where it stands
        _allow_all = true;
        const Came came = run(typed, 60);
        _allow_all = false;
        before.push_back(Kept::Map{{"run", *line.as_text()}, {"ok", came.ok}, {"came", list_of(came.rows)}});
        if (!came.ok) return wrong("what this room begins with did not work: `" + typed + "`: " + (came.not_here.empty() ? came.rows.empty() ? "nothing came" : came.rows.back() : came.not_here));
      }
    _answers.clear(), _labels = 0; // the person's first answer is r1
    _tree = tree();
    Kept made = Kept::Map{{"made", true}, {"files", all_of(_tree)}, {"before", std::move(before)}, {"allowed", list_of(_allowed)}};
    if (!_done.empty()) made["goal"] = goal();
    if (!_wrong_goal.empty()) return wrong(_wrong_goal);
    say(made), _made = true;
  }

  void look(const Kept& row) {
    std::error_code none;
    const std::string named_path = text_at(row, "look");
    Kept out = Kept::Map{{"look", named_path}};
    if (const Kept* n = row.find("n")) out["n"] = *n;
    const fs::path what = at(named_path);
    Texts rows;
    if (fs::is_directory(what, none)) {
      for (const auto& each : fs::directory_iterator(what, none)) rows.push_back(utf8(each.path().filename()) + (each.is_directory(none) ? "/" : ""));
      std::ranges::sort(rows);
    } else if (const auto said = living::read_file(what)) {
      if (said->find('\0') != std::string::npos) rows.push_back(std::format("(not a text, {} bytes)", said->size()));
      else rows = rows_of(*said);
    } else return out["not"] = "there is no '" + named_path + "' in the room", say(out);
    if (rows.size() > most_shown) rows.resize(most_shown);
    out["came"] = list_of(rows), say(out);
  }

  /// Nothing is to be done: whether the session asks something by itself, and whether somebody changed a file.
  void rest() {
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    if (!_made) return;
    hear_question();
    if (_asking || Clock::now() < _looked + std::chrono::milliseconds(300)) return;
    _looked = Clock::now();
    const Tree is = tree();
    if (is == _tree) return void(_seen = is);
    if (is != _seen) return void(_seen = is); // something still writes
    const Kept what = changes(_tree, is);
    _tree = is;
    const Kept::List was = _judged;
    Kept out = Kept::Map{{"files", what}, {"itself", true}}; // nobody asked for this row
    if (!_done.empty())
      if (Kept now = goal(); _judged != was) out["goal"] = std::move(now);
    say(out);
  }

  struct Question {
    std::string id, name;
    std::pair<Texts, Texts> says = {};
    bool first = false;
  };

  const fs::path _files, _in;
  fs::path _git;      ///< in a room that is a repository
  std::string _began; ///< the commit that it began with
  std::mutex _m; ///< the rows'
  std::deque<Kept> _rows;
  std::unique_ptr<Link> _link;
  Aliases _aliases;
  std::map<std::string, loom::Value> _answers;
  int _labels = 0;
  std::optional<Question> _asking;
  std::streampos _asked_to = 0;
  bool _allow_all = false, _made = false, _denied = false;
  Texts _allowed;
  std::deque<std::string> _ready; ///< answers that were given with the line
  std::optional<Kept> _n;
  Kept::List _done, _judged;
  std::string _wrong_goal;
  std::vector<Differs> _differs;
  Tree _tree, _seen;
  Clock::time_point _looked;
};
} // namespace

int room_within() {
  if (!Fence::around_us()) return std::fprintf(stderr, "this is the half of a practice room that runs in its fence, and there is none around it\n"), 2;
  static Within within;
  return within.work();
}

} // namespace terminal
