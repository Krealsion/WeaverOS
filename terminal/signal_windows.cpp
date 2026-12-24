#include "signal.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace terminal {

namespace {
HANDLE as_handle(std::int64_t h) { return reinterpret_cast<HANDLE>(std::intptr_t(h)); }
} // namespace

Signal::Signal() : _h(std::int64_t(reinterpret_cast<std::intptr_t>(::CreateEventW(nullptr, FALSE, FALSE, nullptr)))) {}
Signal::~Signal() { ::CloseHandle(as_handle(_h)); }
void Signal::raise() { ::SetEvent(as_handle(_h)); }
void Signal::wait(const std::vector<std::int64_t>& handles, const std::vector<std::int64_t>&, int most) {
  std::vector<HANDLE> on{as_handle(_h)};
  for (const std::int64_t h : handles) on.push_back(as_handle(h));
  (void)::WaitForMultipleObjects(DWORD(on.size()), on.data(), FALSE, DWORD(most));
}

bool process_runs(unsigned long id) {
  const HANDLE process = ::OpenProcess(SYNCHRONIZE, FALSE, id);
  if (!process) return false;
  const bool runs = ::WaitForSingleObject(process, 0) == WAIT_TIMEOUT;
  ::CloseHandle(process);
  return runs;
}

std::optional<std::string> stranger_took(std::int64_t, std::uint16_t) { return std::string(); }

} // namespace terminal
