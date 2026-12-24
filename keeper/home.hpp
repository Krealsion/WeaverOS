#pragma once

// What is done to a session's home from outside the session: its program put there, its keeper started and
// stopped, and who may come in. weaveros-keeper.exe does each of these for whoever asks (main.cpp): the
// terminal, weaveros.py and the agents' tools. None of it speaks to the session.

#include "system.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace keeper {

/// What came of it, for whoever asked: 0 is done, 1 refused or failed, 2 the command line.
struct Done {
  int code = 0;
  std::string words;
};

/// Whether this folder may be a session's: not there, empty, or one already. `install` replaces folders in
/// it, which is not to be done to somebody's documents.
bool may_be_home(const fs::path& home);

/// Copy the session's program and this keeper into the home: at once the first time, and after that where the
/// next start of the session puts it in place.
Done install(const fs::path& home, const fs::path& from);
/// The built core alone, kept where a running session can take it over: its path.
Done core(const fs::path& home, const fs::path& from);
/// Start the keeper from the home's own copy, apart from whoever asks, unless one is keeping that home.
Done start(const fs::path& home);
Done status(const fs::path& home);
bool is_kept(const fs::path& home); ///< whether a keeper keeps it now
/// The session is started no more once it ends, and then the keeper ends too.
Done stop(const fs::path& home);

struct Guest {
  std::string name;
  int listen = 0;                   ///< the door's port, when there is no guests file yet; 0: the first free one
  bool person = false;
  std::vector<std::string> readers; ///< who else may read a person's log
  std::string was;                  ///< the name it had until now
};
Done add(const fs::path& home, const Guest& guest);
/// A new secret for a guest that runs under an account of its own: in one file, which that account may
/// read and take away. The session keeps its fingerprint. `tool`: the line that takes it, but for the file.
Done pass(const fs::path& home, const std::string& name, std::string account, const std::string& tool);

// ---- for the keeping (keep.cpp) ----

/// The session that is up at this home, as its door.json says, alive and that program still.
std::optional<Process> running_session(const fs::path& home);
/// Copy or move, tried for a while: what has just run may be held a moment longer.
bool put_new_program_in_place(const fs::path& home);
bool put_previous_back(const fs::path& home);
void say(const fs::path& home, const std::string& words); ///< into keeper.log, and to whoever listens

} // namespace keeper
