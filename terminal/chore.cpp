#include "chore.hpp"
#include "commands.hpp"
#include "line_words.hpp"
#include "link.hpp"
#include "place.hpp"

#include <names.hpp>

#include <home.hpp>
#include <living.hpp>
#include <small.hpp>

#include <zen/content_id.hpp>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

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

std::string core_of(const fs::path& folder) { return loom::file_content_id_or_empty(utf8(folder / living::session_core)); }

int start(const fs::path& home, const fs::path& from) {
  std::error_code none;
  if (!fs::is_regular_file(home / "program" / living::session_program, none)) {
    if (const int code = told(keeper::install(home, from))) return code;
  } else if (!keeper::running_session(home) && core_of(from) != core_of(home / "program") && !fs::exists(home / "next", none))
    say("(the session's program is another build than the one here: `update` puts this one in its place)");
  if (!fs::is_regular_file(home / living::keeper_program, none)) // kept by an older one until now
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

/// The session ended and begun again, with its keeper: from then on the newest of each runs. What was loaded comes back
/// with what it kept.
int restart(const fs::path& home, const fs::path& from, const std::string& as) {
  if (!keeper::running_session(home)) return start(home, from);
  {
    Talk talk(home, as);
    if (!talk.let_in(10)) return say("the session is up, and did not let '" + as + "' in to begin it anew: " + talk.why()), 1;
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

// ---- a piece that was handed over built ----

/// Unpack a .zip into this folder with the tar that Windows has. What names a place outside of it is not put
/// there; that nothing was is looked at all the same.
bool unpack(const fs::path& zip, const fs::path& to, std::string* why) {
  wchar_t system[MAX_PATH] = {};
  ::GetSystemDirectoryW(system, MAX_PATH);
  std::wstring line = L"\"" + std::wstring(system) + L"\\tar.exe\" -xf \"" + zip.wstring() + L"\" -C \"" + to.wstring() + L"\"";
  STARTUPINFOW how{sizeof how};
  PROCESS_INFORMATION made{};
  if (!::CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &how, &made)) return *why = std::format("Windows' tar could not be started: error {}", ::GetLastError()), false;
  DWORD code = 1;
  const bool done = ::WaitForSingleObject(made.hProcess, 120'000) == WAIT_OBJECT_0;
  if (done) ::GetExitCodeProcess(made.hProcess, &code);
  else ::TerminateProcess(made.hProcess, 1);
  ::CloseHandle(made.hThread), ::CloseHandle(made.hProcess);
  if (!done || code != 0) return *why = done ? "it is no .zip, or a broken one" : "it took too long to unpack", false;
  std::error_code bad;
  std::uintmax_t size = 0;
  for (const auto& each : fs::recursive_directory_iterator(to, bad)) {
    if (each.is_symlink(bad) || !(each.is_regular_file(bad) || each.is_directory(bad))) return *why = "it has more in it than files and folders", false;
    if (each.is_regular_file(bad)) size += each.file_size(bad);
  }
  return size < 2ull << 30 || (*why = "it is larger than a piece may be", false);
}

int take(const fs::path& home, const fs::path& zip, const std::string& as) {
  std::error_code bad;
  if (!fs::is_regular_file(zip, bad)) return say("there is no " + utf8(zip)), 1;
  const fs::path pieces = Place::here().data / "pieces", fresh = pieces / std::format(".new-{}", ::GetCurrentProcessId());
  fs::remove_all(fresh, bad);
  fs::create_directories(fresh, bad);
  struct Gone { // whatever comes of it
    fs::path what;
    ~Gone() {
      std::error_code none;
      fs::remove_all(what, none);
    }
  } gone{fresh};
  std::string why;
  if (!unpack(zip, fresh, &why)) return say(utf8(zip.filename()) + " could not be taken: " + why), 1;
  // One folder, called as the piece is, with its library in it.
  std::vector<fs::path> in;
  for (const auto& each : fs::directory_iterator(fresh, bad)) in.push_back(each.path());
  const std::string name = in.size() == 1 ? utf8(in[0].filename()) : "";
  // Boxed where it is there: the same file for every system, and it can do no harm to what is the person's.
  const auto built = [&](const fs::path& folder) {
    for (const char* ending : {".wasm", ".dll"})
      if (fs::is_regular_file(folder / (name + ending), bad)) return folder / (name + ending);
    return fs::path{};
  };
  if (!good_name(name) || built(in[0]).empty()) return say(utf8(zip.filename()) + " is no built piece: that is one folder, `<name>`, with `<name>.wasm` in it, or `<name>.dll`"), 1;
  const fs::path to = pieces / name;
  fs::remove_all(to, bad);
  if (!bad) fs::rename(in[0], to, bad);
  if (bad) return say(utf8(to) + " could not be written: " + bad.message()), 1;
  const fs::path library = built(to);
  say("unpacked into " + utf8(to) + (living::is_boxed(library) ? "; it is boxed" : "; it is NATIVE, and can do on this PC what you can"));

  Talk talk(home, as);
  if (!talk.let_in(10)) return say("the session is not there to load it (" + talk.why() + "): `start`, and then `load " + name + " \"" + utf8(library) + "\"`"), 1;
  living::msg::Load load;
  load.name = name, load.path = utf8(library), load.assets = utf8(to / "assets");
  Talk::Answer a = talk.ask(living::desk_role, load);
  if (a.words.find("there is already a piece called '" + name + "'") != std::string::npos) { // a newer one of it
    living::msg::Reload again;
    again.name = name, again.path = load.path;
    a = talk.ask(living::desk_role, again);
  }
  say(a.words);
  return a.ok || a.words.find("waits for the person's decision") != std::string::npos ? 0 : 1;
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
  if (what == "restart") return restart(home, place.session, as);
  if (what == "update") return update(home, place.session, as, why);
  if (what == "take") return take(home, path_of(guest.name), as);
  if (what == "add") return told(keeper::add(home, guest));
  if (what == "pass") return told(keeper::pass(home, guest.name, account, "python \"" + utf8(place.source / "kit" / "guest" / "guest.py") + "\""));
  return say("weaveros --chore start|stop|restart|add|pass|update|take"), 2;
}

} // namespace terminal
