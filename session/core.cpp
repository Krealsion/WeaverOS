// living-core: the session and its Loom, as a library the launcher loads (core_api.h).

#include "core_api.h"
#include "names.hpp"
#include "session.hpp"
#include "small.hpp"

#include <options.hpp>
#include <secret.hpp>

#include <SDL3/SDL.h>

#include <cstdio>
#include <string>

#if defined(_WIN32)
#define LIVING_CORE_EXPORT extern "C" __declspec(dllexport)
#else
#define LIVING_CORE_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {
constexpr const char* help = R"(living-session: one Loom session, kept up, holding many pieces at once.

  --home <folder>     where the session keeps everything: its guests file, the pieces it holds
                      and what each kept, its log, its pictures (default: the current folder)
  --headless          windows nobody sees, for a test
  --sound             play the pieces' sounds, also where no config.txt beside the home says so (`sound` in it)
  --developer         DEVELOPER MODE, for a home whose pieces are your own work in progress: what
                      a guest loads runs without asking you, and each is noted as it comes in.
                      Without it a piece, weave or core runs only when you have allowed its build,
                      in a dialog the session shows (or by a rebuilds-until)
  --approvals-answer-file <file>
                      for a test session only (headless, in a home no keeper keeps): the person's
                      answers are read from lines in <file>, "<name or id> allow|rebuilds|deny",
                      instead of asked in a dialog
  --root-level medium, --root-seconds <n>
                      for such a test session only: the level root's door asks of the window that
                      comes, and how long root stays open without a line
  --stand-in <address>
                      for such a test session only: what is fetched is asked of this server, http://127.0.0.1:<port>,
                      and never of GitHub
  --cut-at <n>        for such a test session only: end before the n-th change to what is
                      installed, as when the power goes
  --clock <time>      for such a test session only: what the clock on the wall says to the pieces as it
                      starts, "2026-12-31 23:58", or with its second and its zone, "2026-12-31 23:58:30+01:00"
  --screen <n>        for such a test session only: a window that drew something waits as it does for a screen
                      of so many pictures a second, to try a piece's pace on one that is not here
  --listen <port>     the door's port in the guests file, when there is none yet and this start
                      writes it (default 7766); after that the file says
  --after <seconds>   end then, for a test
  --core <library>    the session's core to start with (default: living-core.dll beside this)
  --alone             bring nothing back this time; what was loaded stays remembered

exit codes: 0 it was told to end   1 it could not start, or failed   75 there is no display
)";

struct Core {
  living::Session::Options options;
  std::unique_ptr<living::Session> session;
  std::string next;
};
} // namespace

LIVING_CORE_EXPORT int living_core_api() { return LIVING_CORE_API_VERSION; }

LIVING_CORE_EXPORT void* living_core_open(int argc, char** argv, int* exit_code) {
  auto core = std::make_unique<Core>();
  living::Session::Options& o = core->options;
  o.home = std::filesystem::current_path();
  *exit_code = 1;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    const auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : std::string(); };
    if (a == "--home") o.home = living::home_named(next());
    else if (a == "--headless") o.headless = true;
    else if (a == "--sound") o.sound = true;
    else if (a == "--developer") o.developer = true;
    else if (a == "--listen") o.listen = std::stoi(next());
    else if (a == "--after") o.after = std::stod(next());
    else if (a == "--alone") o.alone = true;
    else if (a == "--approvals-answer-file") {
      const std::string file = next();
      if (file.empty())
        return std::fprintf(stderr, "--approvals-answer-file wants a file\n"), nullptr;
      o.approvals_answers = std::filesystem::absolute(std::filesystem::path(file));
    }
    else if (a == "--clock") {
      const std::string time = next();
      if (!(o.clock = zen::read_clock(time)))
        return std::fprintf(stderr, "--clock wants a time, such as \"2026-12-31 23:58\", and not \"%s\"\n", time.c_str()), nullptr;
    }
    else if (a == "--root-level") o.root_least = next() == "medium" ? living::RootPipe::medium : living::RootPipe::high;
    else if (a == "--root-seconds") o.root_idle = std::stod(next());
    else if (a == "--cut-at") o.cut_at = std::stoi(next());
    else if (a == "--stand-in") o.stand_in = next();
    else if (a == "--screen") o.screen = std::stod(next());
    else if (a == "--help" || a == "-h") return std::printf("%s", help), *exit_code = 0, nullptr;
    else return std::fprintf(stderr, "%s is not something this knows; try --help\n", a.c_str()), nullptr;
  }
  // What the person set beside this home: a switch goes before it. Another account's file is not theirs.
  if (const std::filesystem::path file = living::options_of_home(o.home); !file.empty() && living::secret::strangers(file).empty())
    if (const living::Options said = living::Options::read(file); said.there()) o.sound = o.sound || said.yes("sound"); // no file: nobody's session, as a check's
  SDL_SetAppMetadata("living-session", nullptr, nullptr);
  if (o.headless) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    // Nothing else can draw there. Left to find that out, SDL takes half a second for each piece, and more on a busy PC.
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
  }
  // SDL keeps a click to itself that brings the keys into a window. From the desk into a game each would have to be made twice.
  SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    std::fprintf(stderr, "there is no display for the windows of pieces (%s); --headless does without them\n", SDL_GetError());
    *exit_code = living::no_display;
    return nullptr;
  }
  if (o.sound && !o.headless) (void)SDL_InitSubSystem(SDL_INIT_AUDIO);
  try {
    std::filesystem::create_directories(o.home);
    core->session = std::make_unique<living::Session>(o);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "the session could not start: %s\n", e.what());
    SDL_Quit();
    return nullptr;
  }
  *exit_code = 0;
  return core.release();
}

LIVING_CORE_EXPORT int living_core_run(void* c) {
  auto* core = static_cast<Core*>(c);
  try {
    return core->session->run();
  } catch (const std::exception& e) {
    std::fprintf(stderr, "the session could not go on: %s\n", e.what());
    return 1;
  }
}

LIVING_CORE_EXPORT const char* living_core_next(void* c) {
  auto* core = static_cast<Core*>(c);
  const std::u8string text = core->session->next_core().u8string();
  core->next.assign(text.begin(), text.end());
  return core->next.c_str();
}

LIVING_CORE_EXPORT void living_core_close(void* c) {
  auto* core = static_cast<Core*>(c);
  core->session.reset();
  SDL_Quit();
  delete core;
}
