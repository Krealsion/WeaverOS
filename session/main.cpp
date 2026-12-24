// living-session: the launcher. It holds the process, and the session runs in a core it loads,
// `living-core.dll`, with its Loom inside (core_api.h). Asked to give way to a new core, the running
// one puts down what every piece and weave keeps; the launcher ends it, loads the new one and opens
// it, and each comes back with what it kept. The process and its keeper go on; the session's code and
// its Loom are new. A new core that cannot be loaded or opened gives way to the one before.
//
//   living-session --home <folder> [--headless] [--sound] [--developer] [--alone] [--after <seconds>]
//                  [--core <library>]

#include "core_api.h"
#include "launch.hpp"
#include "names.hpp"
#include "small.hpp"

#include <secret.hpp>

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
namespace launch = living::launch;

namespace {

struct CoreImage {
  launch::Library library;
  fs::path copy; ///< the copy it was loaded from: Windows holds a loaded image, and Linux reads it as it runs
  LivingCoreOpenFn open = nullptr;
  LivingCoreRunFn run = nullptr;
  LivingCoreNextFn next = nullptr;
  LivingCoreCloseFn close = nullptr;

  void unload() {
    library.close();
    std::error_code ignored;
    if (!copy.empty()) fs::remove(copy, ignored);
  }
};

/// Load the core at `source` from a fresh copy in `<home>/core`.
bool load_core(const fs::path& source, const fs::path& home, int n, CoreImage* out, std::string* why) {
  std::error_code bad;
  fs::create_directories(home / "core", bad);
  out->copy = home / "core" / ("core-" + std::to_string(launch::own_number()) + "-" + std::to_string(n) + living::library_end);
  fs::copy_file(source, out->copy, fs::copy_options::overwrite_existing, bad);
  if (bad) return *why = "the core could not be copied from " + source.string() + ": " + bad.message(), false;
  // For its status: which core it is. Said before it is loaded, as it reads this when it is.
  launch::say("LIVING_SESSION_CORE", source);
  if (const std::string wrong = out->library.open(out->copy); !wrong.empty())
    return *why = "the core at " + source.string() + " could not be loaded (" + wrong + ")", false;
  const auto get = [&](const char* name) { return out->library.find(name); };
  const auto api = reinterpret_cast<LivingCoreApiFn>(get("living_core_api"));
  out->open = reinterpret_cast<LivingCoreOpenFn>(get("living_core_open"));
  out->run = reinterpret_cast<LivingCoreRunFn>(get("living_core_run"));
  out->next = reinterpret_cast<LivingCoreNextFn>(get("living_core_next"));
  out->close = reinterpret_cast<LivingCoreCloseFn>(get("living_core_close"));
  if (!api || api() != LIVING_CORE_API_VERSION || !out->open || !out->run || !out->next || !out->close) {
    out->unload();
    return *why = source.string() + " is not a session core this launcher can run", false;
  }
  return true;
}

/// Whether `home` may be a session's: not there yet, empty, or one already. A session keeps its house
/// in order, and that is not to be done to somebody's documents.
bool may_be_home(const fs::path& home) {
  std::error_code bad;
  return !fs::exists(home, bad) || fs::is_empty(home, bad) || fs::exists(home / "guests.json", bad) ||
         fs::exists(home / "keeper.py", bad) || fs::exists(home / living::keeper_program, bad);
}

} // namespace

int main(int argc, char** argv) {
  launch::begin();
  fs::path home = fs::current_path();
  fs::path core_source;
  std::vector<char*> args{argv[0]};
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--core" && i + 1 < argc) {
      core_source = fs::absolute(argv[++i]);
    } else {
      if (a == "--home" && i + 1 < argc) home = living::home_named(argv[i + 1]);
      args.push_back(argv[i]);
    }
  }
  if (core_source.empty()) core_source = launch::own_program().parent_path() / living::session_core;

  if (!may_be_home(home))
    return std::fprintf(stderr, "living-session: %s holds something, and is no session's home: name another folder with --home\n",
                        home.string().c_str()), 1;
  std::error_code bad;
  living::secret::close_what_is_made(); // the guests' secrets are in the home, and a person's own log
  if (const std::string theirs = living::secret::strangers_in(home); !theirs.empty())
    return std::fprintf(stderr, "living-session: %s\n", theirs.c_str()), 1;
  fs::create_directories(home, bad);
  // One session a home: a second would write over what the first keeps.
  if (!launch::hold(home / "session.lock"))
    return std::fprintf(stderr, "living-session: a session runs in %s already\n", home.string().c_str()), 1;
  // What a session that was killed left behind; nothing holds it now.
  for (const auto& old : fs::directory_iterator(home / "core", bad))
    if (old.path().extension() == living::library_end) fs::remove(old.path(), bad);
  launch::name_what_brings_it_down(home / "running", home / "crashed");

  // When the process started, for every core's status: a core is new at each hand-over.
  launch::say("LIVING_SESSION_SINCE", living::local_time());

  CoreImage core;
  std::string why;
  int n = 0;
  if (!load_core(core_source, home, ++n, &core, &why)) return std::fprintf(stderr, "living-session: %s\n", why.c_str()), 1;
  fs::path previous_source; ///< the core before this one, until this one has opened
  for (;;) {
    int code = 1;
    void* session = core.open(int(args.size()), args.data(), &code);
    if (session == nullptr && !previous_source.empty()) {
      std::fprintf(stderr, "living-session: the new core did not open; the one before it is back\n");
      core.unload();
      core_source = previous_source;
      if (!load_core(core_source, home, ++n, &core, &why))
        return std::fprintf(stderr, "living-session: %s\n", why.c_str()), 1;
      session = core.open(int(args.size()), args.data(), &code);
    }
    previous_source.clear();
    if (session == nullptr) return core.unload(), code;

    code = core.run(session);
    if (code != LIVING_CORE_HANDING_OVER) {
      core.close(session);
      core.unload();
      fs::remove(home / "crashed", bad); // it ended as it was asked to, so nobody brought it down
      return code;
    }
    const std::string next = core.next(session);
    core.close(session);
    core.unload();
    previous_source = core_source;
    core_source = fs::path(std::u8string(next.begin(), next.end()));
    if (!load_core(core_source, home, ++n, &core, &why)) {
      std::fprintf(stderr, "living-session: %s; the one before it is back\n", why.c_str());
      core_source = std::exchange(previous_source, {});
      if (!load_core(core_source, home, ++n, &core, &why))
        return std::fprintf(stderr, "living-session: %s\n", why.c_str()), 1;
    }
  }
}
