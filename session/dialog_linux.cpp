// There is no dialog on Linux yet (approvals.hpp). A question waits here, unanswered, until it is dropped or the
// session ends: nothing that was not allowed runs, and nobody is said to have answered.

#include "approvals.hpp"

namespace living {

bool Asker::has_dialog() { return false; }

Choice Asker::show(const Question& q) {
  std::unique_lock lock(_m);
  _cv.wait(lock, [&] { return _stop || _dropped == q.id; });
  return Choice::NotNow;
}

} // namespace living
