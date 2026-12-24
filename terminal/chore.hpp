#pragma once

// What the terminal has done for the person that takes a while or outlives a line: `start`, `stop`, `add`,
// `pass`, `update`, `restart`, `take`. Each runs in another process of this same program, with no window (`--chore`), and says
// how it goes line by line (errand.hpp). It needs no Python and no compiler.
//
//   weaveros --chore start|stop|restart|add|pass|update|take --home <home> --as <name> ...

#include <string>
#include <vector>

namespace terminal {

/// What the process exits with: 0 done, 1 refused or failed, 2 the command line.
int chore(const std::vector<std::string>& args);

} // namespace terminal
