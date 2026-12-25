#pragma once

// What came out of a line, without what is another each time: times, builds, numbers of processes. Help shows whether
// an example did what the page says, and a check asks the same: both by this, so that it means one thing.

#include <string>
#include <vector>

namespace terminal {

/// What may differ, as a pattern (ECMAScript's), and what stands in its place then.
struct Differs {
  std::string form, as;
};
/// Those that `help/book.json` lists under "differs", as [{"form": "...", "as": "{time}"}]; where there is no such list, the
/// ones that are known here.
std::vector<Differs> what_differs(const std::string& book);
/// These rows, as they are the same each time. Paths of the room's have `/` on each system.
std::vector<std::string> same_of(const std::vector<std::string>& rows, const std::vector<Differs>& differs);

} // namespace terminal
