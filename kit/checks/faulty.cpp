// check-faulty: a weave with no window that brings the session down in the way it is told, for the check that it is
// named (kit/checks/named.py).

#include <zen/kernel/export.hpp>
#include <zen/weave/weave.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <thread>
#include <vector>
#if defined(_WIN32)
#include <windows.h>
#endif

namespace {

struct Faults {
  std::int64_t n = 0;
  ZEN_SHAPE(Faults, 1, ZEN_FIELDS(n));
};
struct Tell {
  std::int64_t by = 0;
  ZEN_SHAPE(Tell, 1, ZEN_FIELDS(by));
};

/// Without an end, and with something on the stack each time.
int deep(volatile int* before) {
  volatile int here[512];
  here[0] = before ? *before : 0;
  return *here < 0 ? 0 : deep(here) + here[1];
}

#if defined(_WIN32)
/// Uses 100 KB of the 128 KB that its thread has, as a graphics driver's threads do.
DWORD WINAPI with_little(void*) {
  volatile char here[100 * 1024];
  for (std::size_t i = 0; i < sizeof here; i += 1024) here[i] = 1;
  return here[1024];
}
#endif

class Faulty final : public loom::WeaveBase<Faulty, Faults, loom::Accept<Tell>, loom::Emit<>> {
public:
  void on(const Tell& m, loom::Mail&) {
    void* volatile nowhere = nullptr;
    void (*volatile nothing)() = nullptr;
    void* (*volatile fill)(void*, int, std::size_t) = std::memset; // called so, no compiler leaves it out: GCC 14 does, as nobody reads what it writes
    switch (m.by) {
    case 1: *static_cast<volatile int*>(nowhere) = 1; break;
    case 2: nothing(); break;
    case 3: fill(nowhere, 1, std::size_t(100'000 + state_.n)); break;
    case 4: state_.n = deep(nullptr); break;
    case 5: std::abort(); break;
    case 6: std::thread([] { throw std::runtime_error("nobody catches it"); }).join(); break;
    case 7: std::thread([this] { state_.n = deep(nullptr); }).join(); break;
    case 8: std::terminate(); break;
#if defined(_WIN32)
    case 9: (void)std::fputs(nullptr, nullptr); break;
    case 10: __fastfail(7); break;
    case 11: {
      auto* room = static_cast<char*>(std::malloc(100));
      std::memset(room - 16, 0x41, 200), std::free(room), std::free(std::malloc(100));
      break;
    }
    case 12: { // which is no fault, and brings nothing down
      const HANDLE thread = ::CreateThread(nullptr, 128 * 1024, with_little, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
      if (thread != nullptr) (void)::WaitForSingleObject(thread, INFINITE), (void)::CloseHandle(thread);
      break;
    }
#endif
    default: break;
    }
  }
};

} // namespace

ZEN_EXPORT_WEAVE(Faulty)
