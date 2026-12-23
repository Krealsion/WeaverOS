// Two things asked of Windows (session.hpp): the fingerprint of a secret, and who listens on a port already. Loom's door refuses a port that is taken, but cannot say
// by whom; the session looks first, so that its refusal names the process.

#include "session.hpp"

#include <winsock2.h>

#include <iphlpapi.h>

#include <bcrypt.h>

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

Wake::Wake() : _h(::CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
Wake::~Wake() { ::CloseHandle(_h); }
void Wake::raise() { ::SetEvent(_h); }
void Wake::lower() { ::ResetEvent(_h); }

std::string sha256(const std::string& bytes) {
  UCHAR out[32];
  auto* in = reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data()));
  if (::BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, in, ULONG(bytes.size()), out, sizeof out) != 0) return {};
  std::string hex;
  for (const UCHAR b : out) hex += "0123456789abcdef"[b >> 4], hex += "0123456789abcdef"[b & 15];
  return hex;
}

} // namespace living
