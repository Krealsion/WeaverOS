#include "door.hpp"

#include <winsock2.h>

#include <iphlpapi.h>
#include <windows.h>
#include <winternl.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <format>
#include <vector>

namespace living {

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
  unsigned long any = 0;
  for (DWORD i = 0; i < table.dwNumEntries; ++i) {
    const MIB_TCPROW_OWNER_PID& row = table.table[i];
    if (::ntohs(u_short(row.dwLocalPort)) != port) continue;
    if (row.dwLocalAddr == ::htonl(INADDR_LOOPBACK)) return row.dwOwningPid; // who comes to 127.0.0.1 is given to this one
    if (row.dwLocalAddr == INADDR_ANY) any = row.dwOwningPid;                // and to that one when there is no such
  }
  return any;
}

std::string stranger_listens(std::uint16_t) { return {}; }

// Windows opens another account's process to nobody, and yet tells everybody of all there are, with their beginnings, in
// this one list. It is what the Task Manager's is made of.
std::string began(unsigned long process) {
  using Ask = NTSTATUS(NTAPI*)(SYSTEM_INFORMATION_CLASS, PVOID, ULONG, PULONG);
  static const auto ask = reinterpret_cast<Ask>(reinterpret_cast<void*>(::GetProcAddress(::GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation")));
  if (process == 0 || ask == nullptr) return {};
  constexpr NTSTATUS too_small = NTSTATUS(0xC0000004L);
  std::vector<std::uint64_t> room(1 << 17); // 1 MB
  NTSTATUS got = too_small;
  for (int tries = 0; got == too_small && tries < 6; ++tries) {
    if (tries) room.resize(room.size() * 2);
    got = ask(SystemProcessInformation, room.data(), ULONG(room.size() * sizeof(std::uint64_t)), nullptr);
  }
  if (got < 0) return {};
  const auto* at = reinterpret_cast<const unsigned char*>(room.data());
  while (true) {
    const auto& one = *reinterpret_cast<const SYSTEM_PROCESS_INFORMATION*>(at);
    if (std::uintptr_t(one.UniqueProcessId) == process) {
      std::int64_t when = 0;
      std::memcpy(&when, at + 32, sizeof when); // its CreateTime, which winternl.h has under Reserved1
      return std::to_string(when);
    }
    if (one.NextEntryOffset == 0) return {};
    at += one.NextEntryOffset;
  }
}

namespace {
/// Whether this process is one of the account that asks. Windows opens no other's to it.
bool ours(unsigned long process) {
  const auto user = [](HANDLE of, std::vector<std::uint64_t>* room) {
    HANDLE token = nullptr;
    DWORD n = 0;
    room->assign(64, 0);
    const bool ok = of != nullptr && ::OpenProcessToken(of, TOKEN_QUERY, &token) && ::GetTokenInformation(token, TokenUser, room->data(), DWORD(room->size() * sizeof(std::uint64_t)), &n);
    if (token) ::CloseHandle(token);
    return ok ? reinterpret_cast<const TOKEN_USER*>(room->data())->User.Sid : nullptr;
  };
  std::vector<std::uint64_t> mine, its;
  const HANDLE h = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process);
  const PSID a = user(::GetCurrentProcess(), &mine), b = user(h, &its);
  if (h) ::CloseHandle(h);
  return a && b && ::EqualSid(a, b);
}
} // namespace

std::string not_its_door(const Door& door) {
  // A number is given again once its process is gone, and who starts enough programs is given it: so its beginning too. A
  // session from before that was written down is the person's own program, or is not told.
  const unsigned long pid = std::strtoul(door.pid.c_str(), nullptr, 10);
  const bool same = door.began.empty() ? ours(pid) : began(pid) == door.began;
  const unsigned long there = who_listens(door.port); // last, as it may be another in a moment
  if (there != 0 && there == pid && same) return {};
  if (there == 0) return std::format("nobody listens at 127.0.0.1:{}, where the session was: it is not running now", door.port);
  const std::string stranger = std::format("the process {} listens at 127.0.0.1:{}, and ", there, door.port), nothing = ": nothing was said to it", waits = nothing + ". It may be waiting for your secret";
  if (there != pid) return stranger + "is not the session that has its door there, " + (door.pid.empty() ? "which does not say its number" : door.pid) + waits;
  if (!door.began.empty()) return stranger + "has the number of the session, and began at another time" + waits;
  return stranger + "whose it is cannot be told, as the session is from before it wrote that down" + nothing;
}

} // namespace living
