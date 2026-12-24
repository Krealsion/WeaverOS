#include "system.hpp"

#include <winsock2.h>

#include <iphlpapi.h>
#include <windows.h>

#include <vector>

namespace living {

unsigned long own_number() { return ::GetCurrentProcessId(); }

// Loom's door refuses a port that is taken, but cannot say by whom; the session looks first, so that its
// refusal names the process.
unsigned long who_listens(std::uint16_t port) {
  ULONG size = 0;
  (void)::GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0);
  std::vector<std::uint64_t> room;
  DWORD got = ERROR_INSUFFICIENT_BUFFER;
  for (int tries = 0; got == ERROR_INSUFFICIENT_BUFFER && tries < 5; ++tries) {
    room.assign(size / sizeof(std::uint64_t) + 64, 0); // it may have grown since it was asked
    size = ULONG(room.size() * sizeof(std::uint64_t));
    got = ::GetExtendedTcpTable(room.data(), &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0);
  }
  if (got != NO_ERROR) return 0; // not known: the door is tried
  const auto& table = *reinterpret_cast<const MIB_TCPTABLE_OWNER_PID*>(room.data());
  for (DWORD i = 0; i < table.dwNumEntries; ++i) {
    const MIB_TCPROW_OWNER_PID& row = table.table[i];
    const bool here = row.dwLocalAddr == ::htonl(INADDR_LOOPBACK) || row.dwLocalAddr == INADDR_ANY;
    if (here && ::ntohs(u_short(row.dwLocalPort)) == port) return row.dwOwningPid;
  }
  return 0;
}

// Whoever will not share it with a writer is refused while there is one.
bool written_to(const std::filesystem::path& file) {
  const HANDLE alone = ::CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
  if (alone == INVALID_HANDLE_VALUE) return ::GetLastError() == ERROR_SHARING_VIOLATION;
  ::CloseHandle(alone);
  return false;
}

namespace {
HANDLE event(std::int64_t h) { return reinterpret_cast<HANDLE>(std::intptr_t(h)); }
} // namespace
std::string stranger_listens(std::uint16_t) { return {}; }

Wake::Wake() : _h(std::int64_t(reinterpret_cast<std::intptr_t>(::CreateEventW(nullptr, TRUE, FALSE, nullptr)))) {}
Wake::~Wake() { ::CloseHandle(event(_h)); }
void Wake::raise() { ::SetEvent(event(_h)); }
void Wake::lower() { ::ResetEvent(event(_h)); }

DisplayGone::DisplayGone(std::function<void()>) {}
DisplayGone::~DisplayGone() = default;

ToldToEnd::ToldToEnd() = default;
ToldToEnd::~ToldToEnd() = default;
std::string ToldToEnd::how() const { return {}; }

// The session's program may be from before there was a box, with a newer core in it; and to look for what runs a
// module only as the first one is opened would end the session.
bool box_is_here() {
  static HMODULE there = nullptr;
  if (!there) there = ::LoadLibraryExW(L"wasmtime.dll", nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
  return there != nullptr;
}

} // namespace living
