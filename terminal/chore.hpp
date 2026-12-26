#pragma once

// What the terminal has done for the person that takes a while or outlives a line: `start`, `stop`, `add`,
// `pass`, `update`, `restart`, `take`. Each runs in another process of this same program, with no window (`--chore`), and says
// how it goes line by line (errand.hpp). It needs no Python and no compiler.
//
//   weaveros --chore start|stop|restart|add|pass|update|take --home <home> --as <name> ...
//   weaveros --chore newer-look, and newer-take [<version> <sum>] (newer_chore.hpp)

#include <string>
#include <vector>

namespace terminal {

/// What the process exits with: 0 done, 1 refused or failed, 2 the command line.
int chore(const std::vector<std::string>& args);

/// Where a keeper goes to that was there and then is not.
inline constexpr const char* taken_away =
#if defined(_WIN32)
    "A virus scanner may have taken it away, as one does with programs it does not know: Windows Security says so, under \"Protection history\".";
#else
    "Something ended it: keeper.log in the session's home says when it was last there.";
#endif

} // namespace terminal
