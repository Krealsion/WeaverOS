#pragma once

// One file in another's place, in one step, so that whoever reads it finds the old one or the new.
//
//     const bool went = living::replaced([&] { return fs::rename(next, file, bad), !bad; });

#include <chrono>
#include <thread>

namespace living {

/// `once` puts it there and says whether that went. Windows refuses it while anybody has the old one open, and somebody
/// may at any moment: a guest that reads door.json, or what looks for viruses. So there it is done until it goes, for a
/// second at most.
template <class Once> bool replaced(Once once) {
#if defined(_WIN32)
  for (int tries = 0; tries < 50; ++tries) {
    if (once()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
#endif
  return once();
}

} // namespace living
