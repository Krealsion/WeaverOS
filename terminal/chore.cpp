#include "chore.hpp"
#include "commands.hpp"
#include "link.hpp"
#include "place.hpp"

#include <home.hpp>
#include <living.hpp>
#include <small.hpp>

#include <zen/content_id.hpp>

#include <chrono>
#include <cstdio>
#include <format>
#include <thread>

namespace terminal {

namespace {

namespace fs = std::filesystem;
using living::path_of;
using living::utf8;
using Clock = std::chrono::steady_clock;

void say(const std::string& words) { std::printf("%s\n", words.c_str()), std::fflush(stdout); }

/// A guest's connection, asked one thing after another.
class Talk {
public:
  Talk(const fs::path& home, const std::string& name) : _link(Link::Setup{home, name, 100, {}}) {}
  bool let_in(double seconds) {
    return until(seconds, [&] { return _link.standing().connected; });
  }
  std::string why() const { return _link.standing().words; }
  std::uint64_t session() const { return _link.standing().session; }

  struct Answer {
    bool ok = false; ///< answered, and not with a no
    std::string words;
    std::optional<loom::Value> value;
  };
  template <class M>
  Answer ask(const char* role, const M& m, double seconds = 30) {
    std::shared_ptr<const loom::Schema> shape;
    if (!until(15, [&] { return (shape = _link.shape(M::zen_name, M::zen_version)) != nullptr || _link.no_such_shape(M::zen_name, M::zen_version); }) || !shape)
      return {false, std::string("the session does not know ") + M::zen_name + ": it is older than this", {}};
    const std::uint64_t asked = _link.ask({role}, loom::to_value(m), seconds);
    Answer out{false, "no answer came", {}};
    (void)until(seconds + 5, [&] {
      for (Arrival& a : _link.take())
        if (a.ask == asked) {
          out = {a.kind == Arrival::Kind::Answer, a.words, a.value};
          if (a.value) {
            out.words.clear();
            for (const std::string& line : shown(*a.value)) out.words += (out.words.empty() ? "" : "\n") + line;
          }
          return true;
        }
      return false;
    });
    return out;
  }

private:
  template <class Test>
  static bool until(double seconds, Test test) {
    const auto end = Clock::now() + std::chrono::duration<double>(seconds);
    while (!test()) {
      if (Clock::now() >= end) return false;
      std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    return true;
  }
  Link _link;
};

int told(const keeper::Done& d) { return say(d.words), d.code; }

std::string core_of(const fs::path& folder) { return loom::file_content_id_or_empty(utf8(folder / "living-core.dll")); }

int start(const fs::path& home, const fs::path& from) {
  std::error_code none;
  if (!fs::is_regular_file(home / "program" / keeper::session_program, none)) {
    if (const int code = told(keeper::install(home, from))) return code;
  } else if (!keeper::running_session(home) && core_of(from) != core_of(home / "program") && !fs::exists(home / "next", none))
    say("(the session's program is another build than the one here: `update` puts this one in its place)");
  if (!fs::is_regular_file(home / keeper::own_program, none)) // kept by an older one until now
    if (const int code = told(keeper::install(home, from))) return code;
  return told(keeper::start(home));
}

/// The keeper first, so that it does not start the session again; then the session, by its desk.
int stop(const fs::path& home, const std::string& as) {
  if (const int code = told(keeper::stop(home))) return code;
  const auto up = keeper::running_session(home);
  if (!up) return say("no session runs"), 0;
  Talk talk(home, as);
  if (!talk.let_in(10)) return say("the session is up, and did not let '" + as + "' in to end it: " + talk.why()), 1;
  const Talk::Answer a = talk.ask(living::desk_role, living::msg::Shutdown{"`stop` in the terminal"});
  say(a.words);
  return a.ok ? 0 : 1;
}

/// The core and the program that are here, into the running session, once the person allows it.
int update(const fs::path& home, const fs::path& from, const std::string& as, const std::string& why) {
  const std::string build = core_of(from);
  if (build.empty()) return say("there is no session's core in " + utf8(from)), 1;
  if (!keeper::running_session(home)) {
    const int code = told(keeper::install(home, from));
    return code ? code : (say("no session runs, so nobody is asked: `start` starts this one"), 0);
  }
  Talk talk(home, as);
  if (!talk.let_in(10)) return say("the session did not let '" + as + "' in: " + talk.why()), 1;
  // Its status names the core it runs: one it was handed by its build, and one it was started with by its file.
  const auto runs = [&] {
    const std::string status = talk.ask(living::desk_role, living::msg::AskStatus{}).words;
    return status.find("core-" + build) != std::string::npos || (status.find(utf8(home / "program" / "living-core.dll")) != std::string::npos && core_of(home / "program") == build);
  };
  if (runs()) return say("this build runs already"), core_of(home / "program") == build ? 0 : told(keeper::install(home, from));

  living::turns::Take take;
  take.why = "update: " + why;
  const Talk::Answer lock = talk.ask(living::turns::role, take);
  const loom::Cell* ok = lock.value ? lock.value->get("ok") : nullptr;
  if (!ok || !ok->is(loom::Kind::Bool) || !ok->as_bool()) return say("the session's lock is not free: " + lock.words), 1;
  const auto give = [&] { (void)talk.ask(living::turns::role, living::turns::Give{}); };

  const keeper::Done core = keeper::core(home, from);
  if (core.code) return give(), told(core);
  Talk::Answer a = talk.ask(living::desk_role, living::msg::HandOver{why, core.words}, 120);
  say(a.words);
  if (a.words.find("waits for the person's decision") != std::string::npos) {
    say("waiting up to 15 minutes for your answer in the session's dialog");
    a = talk.ask(living::desk_role, living::msg::AwaitApproval{"core"}, 900);
    say(a.words);
  }
  if (!a.ok) return give(), 1;
  const auto end = Clock::now() + std::chrono::seconds(40);
  bool in = false;
  while (!in && Clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(500)), in = talk.let_in(5) && runs();
  if (!in) return say("the session does not run the new core: `log` says why, and session.out in " + utf8(home)), 1;
  give();
  say("the new core runs, and everything came back in it");
  return told(keeper::install(home, from)); // allowed, and running: from the next start on it is the program that starts
}

} // namespace

int chore(const std::vector<std::string>& args) {
  std::string what = args.empty() ? "" : args[0], as, why, account;
  fs::path home = Place::here().home;
  keeper::Guest guest;
  for (std::size_t i = 1; i < args.size(); ++i) {
    const std::string& a = args[i];
    const auto next = [&] { return i + 1 < args.size() ? args[++i] : std::string{}; };
    if (a == "--home") home = path_of(next());
    else if (a == "--as") as = next();
    else if (a == "--why") why = next();
    else if (a == "--person") guest.person = true;
    else if (a == "--reader") guest.readers.push_back(next());
    else if (a == "--was") guest.was = next();
    else if (guest.name.empty()) guest.name = a;
    else account = a;
  }
  const Place& place = Place::here();
  if (what == "start") return start(home, place.session);
  if (what == "stop") return stop(home, as);
  if (what == "update") return update(home, place.session, as, why);
  if (what == "add") return told(keeper::add(home, guest));
  if (what == "pass") return told(keeper::pass(home, guest.name, account, "python \"" + utf8(place.source / "kit" / "guest" / "guest.py") + "\""));
  return say("weaveros --chore start|stop|add|pass|update"), 2;
}

} // namespace terminal
