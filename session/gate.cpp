// What the desk's gate asks of this system (gate.hpp).

#include "gate.hpp"

#include "approvals.hpp"
#include "root_pipe.hpp"
#include "small.hpp"

namespace living {

bool is_an_address(const std::string& asked) {
  const bool zip = asked.size() > 4 && same_name(asked.substr(asked.size() - 4), ".zip");
  return !zip && asked.find_first_of("/:.") != std::string::npos;
}
bool names_no_library(const std::string& path) { return !path.empty() && !is_library(path_of(path)); }
bool root_is_here() { return RootPipe::there; }
bool programs_presses_are_told() { return Asker::tells_programs; }

} // namespace living
