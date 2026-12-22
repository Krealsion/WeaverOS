// Who listens on a port already (session.hpp). Loom's door asks Windows for a port in a way that lets
// two programs have it, and a guest then reaches either, so the session looks before it opens.

#include "session.hpp"

#include <winsock2.h>

#include <iphlpapi.h>

namespace living {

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

} // namespace living
