// weaveros-keeper.exe: keeps a session up, and does what is done to its home from outside (home.hpp). It has
// no window and needs nothing beside it; the one that keeps a home runs from that home.

#include "home.hpp"
#include "keep.hpp"

#include <secret.hpp>
#include <small.hpp>

#include <cstdio>
#include <string>

namespace {
constexpr const char* help = R"(weaveros-keeper: keeps a session up, starts it again when it ends, and writes down each time.

  weaveros-keeper install --home <home> --from <folder>   put the session's program, and this, into the home;
                                                          when it runs already, at its next start
  weaveros-keeper core    --home <home> --from <folder>   the core alone, where a running session can take it
  weaveros-keeper start   --home <home>                   keep it up, apart from whoever asks
  weaveros-keeper status  --home <home>
  weaveros-keeper stop    --home <home>                   start it no more once it ends
  weaveros-keeper run     --home <home>                   what `start` starts
  weaveros-keeper add <name>  --home <home> [--listen <port>] [--person] [--reader <name>]... [--was <name>]
  weaveros-keeper pass <name> [<account>] --home <home> --tool "<the line that takes a pass>"

`<home>/session.args`, when it is there, gives the session more words, one a line. `<home>/keeper.log` has each
start and end, and what brought it down.

exit codes: 0 done   1 refused or failed   2 the command line
)";
}

int main(int argc, char** argv) {
  using namespace keeper;
  speak_utf8();
  living::secret::close_what_is_made(); // secrets are in a home
  std::string what = argc > 1 ? argv[1] : "", name, account, tool;
  fs::path home, from;
  Guest guest;
  for (int i = 2; i < argc; ++i) {
    const std::string a = argv[i];
    const auto next = [&] { return i + 1 < argc ? std::string(argv[++i]) : std::string{}; };
    if (a == "--home") home = living::home_named(living::path_of(next()));
    else if (a == "--from") from = fs::absolute(living::path_of(next()));
    else if (a == "--listen") guest.listen = std::atoi(next().c_str());
    else if (a == "--person") guest.person = true;
    else if (a == "--reader") guest.readers.push_back(next());
    else if (a == "--was") guest.was = next();
    else if (a == "--tool") tool = next();
    else if (!a.starts_with("--") && name.empty()) name = a;
    else if (!a.starts_with("--") && account.empty()) account = a;
    else return std::fprintf(stderr, "%s is not something this knows\n%s", a.c_str(), help), 2;
  }
  if (what.empty() || what == "--help" || home.empty()) return std::fputs(help, what == "--help" ? stdout : stderr), what == "--help" ? 0 : 2;
  if (what != "status") // which writes nothing
    if (const std::string theirs = living::secret::strangers_in(home); !theirs.empty()) return std::fprintf(stderr, "keeper: %s\n", theirs.c_str()), 1;
  try {
    if (what == "run") return keep(home);
    guest.name = name;
    const bool wants_from = what == "install" || what == "core", wants_name = what == "add" || what == "pass";
    if ((wants_from && from.empty()) || (wants_name && name.empty())) return std::fprintf(stderr, "`%s` wants %s\n", what.c_str(), wants_from ? "--from <the built session's folder>" : "a name"), 2;
    const Done d = what == "install" ? install(home, from)
                   : what == "core"  ? core(home, from)
                   : what == "start" ? start(home)
                   : what == "status" ? keeper::status(home)
                   : what == "stop"  ? stop(home)
                   : what == "add"   ? add(home, guest)
                   : what == "pass"  ? pass(home, name, account, tool)
                                     : Done{2, help};
    std::fprintf(d.code == 0 ? stdout : stderr, "%s\n", d.words.c_str());
    // Said here too, and not in the session's log alone: whoever lets a guest in may never have read that.
    if (d.code == 0 && what != "status" && fs::is_directory(home))
      if (const std::string open = living::secret::close_folder(home); !open.empty()) std::fprintf(stderr, "keeper: %s\n", open.c_str());
    return d.code;
  } catch (const std::exception& e) { // nobody sees this program's window: what ends it is written down
    if (what == "run") say(home, std::string("the keeper ends, by a fault of its own: ") + e.what());
    return std::fprintf(stderr, "keeper: %s\n", e.what()), 1;
  }
}
