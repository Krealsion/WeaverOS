#include "chore.hpp"
#include "commands.hpp"
#include "link.hpp"
#include "newer_chore.hpp"
#include "place.hpp"
#include "room.hpp"
#include "terminal.hpp"
#include "window.hpp"

#include <names.hpp>

#include <home.hpp>
#include <living.hpp>
#include <small.hpp>

#include <zen/content_id.hpp>

#include <chrono>
#include <cstdio>
#include <optional>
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

std::string core_of(const fs::path& folder) { return loom::file_content_id_or_empty(utf8(folder / living::session_core)); }

int start(const fs::path& home, const fs::path& from) {
  std::error_code none;
  if (!fs::is_regular_file(home / "program" / living::session_program, none)) {
    if (const int code = told(keeper::install(home, from))) return code;
  } else if (!keeper::running_session(home) && core_of(from) != core_of(home / "program") && !fs::exists(home / "next", none))
    say("(the session's program is another build than the one here: `update` puts this one in its place)");
  if (!fs::is_regular_file(home / living::keeper_program, none)) // kept by an older one until now
    if (const keeper::Done d = keeper::install(home, from); d.code) {
      if (told(d), d.words.find("there is no ") != std::string::npos && d.words.ends_with(living::keeper_program)) say(taken_away);
      return d.code;
    }
  if (const int code = told(keeper::start(home))) return code;
  // That it was started says little when it is gone a moment later, and no session comes up.
  const auto end = Clock::now() + std::chrono::seconds(20);
  for (bool was = false; !keeper::running_session(home) && Clock::now() < end; std::this_thread::sleep_for(std::chrono::milliseconds(100))) {
    const bool is = keeper::is_kept(home); // not yet, as it begins
    if (was && !is) break;
    was = is;
  }
  if (!keeper::is_kept(home)) return say(std::string("the keeper is gone again. ") + taken_away), 1;
  return 0;
}

/// Whether a session that runs gives no answer, as something in it does not come to an end. Once many have knocked, its
/// door takes no more either.
bool stands_still(const Talk& talk) { return talk.why() == Link::no_answer || talk.why() == Link::none_up; }
constexpr const char* end_it = "Something in it does not come to an end. `restart now` ends it and begins it anew: what is loaded comes back with what it "
                               "kept, up to 15 seconds old. When it is your own code that does it, mend and build that first";

/// The keeper first, so that it does not start the session again; then the session, by its desk.
int stop(const fs::path& home, const std::string& as, bool now) {
  if (const int code = told(keeper::stop(home))) return code;
  const auto up = keeper::running_session(home);
  if (!up) return say("no session runs"), 0;
  Talk talk(home, as);
  if (!talk.let_in(10)) {
    if (now) return up->end(), say("it did not answer, and is ended"), 0;
    if (stands_still(talk)) return say(std::format("the session runs (process {}), and does not answer. {}", up->id(), end_it)), 1;
    return say("the session is up, and did not let '" + as + "' in to end it: " + talk.why()), 1;
  }
  const Talk::Answer a = talk.ask(living::desk_role, living::msg::Shutdown{"`stop` in the terminal"});
  say(a.words);
  return a.ok ? 0 : 1;
}

/// The session ended and begun again, with its keeper: from then on the newest of each runs. What was loaded comes back
/// with what it kept. `now`: also one that stands still, which hears nobody, and is ended as the Task Manager would.
int restart(const fs::path& home, const fs::path& from, const std::string& as, bool now) {
  const auto up = keeper::running_session(home);
  if (!up) return start(home, from);
  if (Talk talk(home, as); !talk.let_in(10)) {
    if (!stands_still(talk)) return say("the session is up, and did not let '" + as + "' in to begin it anew: " + talk.why()), 1;
    if (!now) return say(std::format("the session runs (process {}), and does not answer. {}", up->id(), end_it)), 1;
    if (const keeper::Done d = keeper::stop(home); d.code) return told(d);
    up->end();
    say("it did not answer, and is ended");
  } else {
    if (const keeper::Done d = keeper::stop(home); d.code) return told(d);
    const Talk::Answer a = talk.ask(living::desk_role, living::msg::Shutdown{"`restart` in the terminal"});
    if (!a.ok) return say(a.words), (void)keeper::start(home), 1; // kept as it was
  }
  const auto end = Clock::now() + std::chrono::seconds(30);
  while ((keeper::running_session(home) || keeper::is_kept(home)) && Clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(50));
  if (const keeper::Done d = keeper::start(home); d.code) return told(d);
  Talk back(home, as);
  if (!back.let_in(30)) return say("the session did not come back within 30 seconds: keeper.log in " + utf8(home) + " says why. `start` tries it again"), 1;
  return say("the session is back, and what was loaded in it, with what it kept"), 0;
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
    return status.find("core-" + build) != std::string::npos || (status.find(utf8(home / "program" / living::session_core)) != std::string::npos && core_of(home / "program") == build);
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
  if (a.words.find("waits for the person's decision") == std::string::npos) say(a.words);
  else { // no refusal yet, though the session answers so: it is their own to say
    say("the session asks you in its dialog whether it may, and this waits for your answer, however long that takes");
    a = talk.ask(living::desk_role, living::msg::AwaitApproval{"core"}, 7 * 24 * 3600); // whenever it takes over, it is put in for the next start as well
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

/// For a script, which has no terminal: what `take` does there is the session's to do (session/apps.cpp).
int take(const fs::path& home, const fs::path& zip, const std::string& as) {
  Talk talk(home, as);
  if (!talk.let_in(10)) return say("the session is not there to take it (" + talk.why() + "): `start` starts it"), 1;
  const Talk::Answer a = talk.ask(living::desk_role, living::msg::Take{utf8(fs::absolute(zip))}, 300);
  return say(a.words), a.ok ? 0 : 1;
}

} // namespace

int chore(const std::vector<std::string>& args) {
  std::string what = args.empty() ? "" : args[0], as, why, account;
  if (what == "room") return room({args.begin() + 1, args.end()});
  if (what == "room-within") return room_within();
  fs::path home = Place::here().home;
  keeper::Guest guest;
  bool now = false;
  for (std::size_t i = 1; i < args.size(); ++i) {
    const std::string& a = args[i];
    const auto next = [&] { return i + 1 < args.size() ? args[++i] : std::string{}; };
    if (a == "--home") home = path_of(next());
    else if (a == "--as") as = next();
    else if (a == "--why") why = next();
    else if (a == "--now") now = true;
    else if (a == "--person") guest.person = true;
    else if (a == "--reader") guest.readers.push_back(next());
    else if (a == "--was") guest.was = next();
    else if (guest.name.empty()) guest.name = a;
    else account = a;
  }
  const Place& place = Place::here();
  if (as.empty()) as = Settings::read(place.own() / "settings.json").name; // for who has only this program at hand, as an installer
  if (what == "open") return the_other(place.data).empty() ? 1 : (say(utf8(the_other(place.data))), 0);
  if (what == "quit") return quit_the_other(place.data, 8) ? 0 : (say("something still runs in a tab of it"), 1);
  if (what == "start") return start(home, place.session);
  if (what == "stop") return stop(home, as, now);
  if (what == "restart") return restart(home, place.session, as, now);
  if (what == "update") return update(home, place.session, as, why);
  if (what == "newer-look" || what == "newer-peek") return newer_look(what == "newer-peek");
  if (what == "newer-take") return newer_take(guest.name, account); // the version, and the sum of its installer
  if (what == "take") return take(home, path_of(guest.name), as);
  if (what == "words") return say(as_json()), 0;
  if (what == "add") return told(keeper::add(home, guest));
  if (what == "pass") return told(keeper::pass(home, guest.name, account, (python().empty() ? "python" : utf8(python().stem())) + " \"" + utf8(place.source / "kit" / "guest" / "guest.py") + "\""));
  return say("weaveros --chore start|stop|restart|add|pass|update|newer-look|newer-take|take|words|open|quit|room"), 2;
}

} // namespace terminal
