#include "system.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winioctl.h>

#include <algorithm>

namespace living {

unsigned long own_number() { return ::GetCurrentProcessId(); }

namespace {
double clock_ms() {
  LARGE_INTEGER now, a_second;
  ::QueryPerformanceCounter(&now), ::QueryPerformanceFrequency(&a_second);
  return double(now.QuadPart) * 1000 / double(a_second.QuadPart);
}
std::uint64_t cycles() {
  ULONG64 n = 0;
  return ::QueryThreadCycleTime(::GetCurrentThread(), &n) ? n : 0;
}
} // namespace
Worked::Worked() : _began(clock_ms()), _had(cycles()) {}
double Worked::by_clock() const { return clock_ms() - _began; }
double Worked::ms() const {
  // Windows says a thread's time in milliseconds only to the nearest 16, and else in cycles, of which it does not say how
  // many are a millisecond. No thread has more of them than there were: the most that one ever had in a time is all of them.
  static double in_a_ms = 0;
  const double had = double(cycles() - _had), took = by_clock();
  if (took > 0.2) in_a_ms = std::max(in_a_ms, had / took);
  return in_a_ms > 0 ? std::min(had / in_a_ms, took) : took;
}

// Whoever will not share it with a writer is refused while there is one.
bool same_disk(const std::filesystem::path& a, const std::filesystem::path& b) {
  const auto disk = [](const std::filesystem::path& folder) {
    wchar_t top[1024] = {}, id[64] = {};
    if (!::GetVolumePathNameW(folder.c_str(), top, DWORD(std::size(top)))) return std::wstring();
    return ::GetVolumeNameForVolumeMountPointW(top, id, DWORD(std::size(id))) ? std::wstring(id) : std::wstring(top);
  };
  const std::wstring one = disk(a);
  return !one.empty() && one == disk(b);
}

bool written_to(const std::filesystem::path& file) {
  const HANDLE alone = ::CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
  if (alone == INVALID_HANDLE_VALUE) return ::GetLastError() == ERROR_SHARING_VIOLATION;
  ::CloseHandle(alone);
  return false;
}

namespace {
HANDLE event(std::int64_t h) { return reinterpret_cast<HANDLE>(std::intptr_t(h)); }
} // namespace

Wake::Wake() : _h(std::int64_t(reinterpret_cast<std::intptr_t>(::CreateEventW(nullptr, TRUE, FALSE, nullptr)))) {}
Wake::~Wake() { ::CloseHandle(event(_h)); }
void Wake::raise() { ::SetEvent(event(_h)); }
void Wake::lower() { ::ResetEvent(event(_h)); }

DisplayGone::DisplayGone(std::function<void()>) {}
DisplayGone::~DisplayGone() = default;

ToldToEnd::ToldToEnd() = default;
ToldToEnd::~ToldToEnd() = default;
std::string ToldToEnd::how() const { return {}; }

namespace {

/// What a link at this place leads to, as it is written there; empty when it is none. It is read and not followed.
std::wstring led_to(const std::wstring& at) {
  if (const DWORD is = ::GetFileAttributesW(at.c_str()); is == INVALID_FILE_ATTRIBUTES || !(is & FILE_ATTRIBUTE_REPARSE_POINT)) return {};
  const HANDLE h = ::CreateFileW(at.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
  if (h == INVALID_HANDLE_VALUE) return {};
  alignas(8) unsigned char room[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];
  DWORD n = 0;
  const bool read = ::DeviceIoControl(h, FSCTL_GET_REPARSE_POINT, nullptr, 0, room, sizeof room, &n, nullptr) != 0;
  ::CloseHandle(h);
  struct Link { // as ntifs.h has it, which programs do without: of a junction, and with `flags` of a symbolic link
    ULONG tag;
    USHORT length, reserved, at, bytes, shown_at, shown_bytes;
  };
  const auto& link = *reinterpret_cast<const Link*>(room);
  const std::size_t head = sizeof(Link) + (link.tag == IO_REPARSE_TAG_SYMLINK ? sizeof(ULONG) : 0);
  if (!read || (link.tag != IO_REPARSE_TAG_SYMLINK && link.tag != IO_REPARSE_TAG_MOUNT_POINT) || head + link.at + link.bytes > n) return {};
  return {reinterpret_cast<const wchar_t*>(room + head + link.at), link.bytes / sizeof(wchar_t)};
}

} // namespace

bool on_a_disk_here(const std::string& path) {
  if (path.empty()) return true;
  const std::u8string utf(path.begin(), path.end());
  std::wstring left = std::filesystem::path(utf).wstring();
  for (int links = 0; links < 40; ++links) {
    if (left.starts_with(L"\\??\\")) { // as a link has it: a drive follows, or a device
      left.erase(0, 4);
      if (left.size() < 3 || left[1] != L':' || left[2] != L'\\') return false;
    }
    wchar_t whole[4096];
    const DWORD n = ::GetFullPathNameW(left.c_str(), DWORD(std::size(whole)), whole, nullptr); // it looks at no disk
    // `C:\...`, and not `\\machine\folder`, `\\?\` or `\\.\`, which is before any device, and what NUL and the like come to.
    if (n < 3 || n >= std::size(whole) || whole[1] != L':' || whole[2] != L'\\') return false;
    left = whole;
    wchar_t device[1024];
    if (::QueryDosDeviceW(left.substr(0, 2).c_str(), device, DWORD(std::size(device))) == 0) return true; // no such drive: nothing is there
    if (const std::wstring is = device; is.starts_with(L"\\??\\")) { // a letter that stands for a folder
      left = is + left.substr(2);
      continue;
    } else if (is.find(L"\\Mup") != std::wstring::npos || is.find(L"Redirector") != std::wstring::npos || ::GetDriveTypeW(left.substr(0, 3).c_str()) == DRIVE_REMOTE) return false;
    bool led = false;
    for (std::size_t end = left.find(L'\\', 3); !led; end = left.find(L'\\', end + 1)) {
      const std::wstring at = left.substr(0, end);
      if (std::wstring to = led_to(at); !to.empty() && !to.starts_with(L"\\??\\Volume{")) { // a disk with no letter is one here
        if (!to.starts_with(L'\\') && to.find(L':') == std::wstring::npos) to = at.substr(0, at.rfind(L'\\') + 1) + to; // from where it is
        left = to + (end == std::wstring::npos ? L"" : left.substr(end)), led = true;
      }
      if (end == std::wstring::npos) break;
    }
    if (!led) return true;
  }
  return false; // links that lead round in a circle
}

bool person_is_at(int* x, int* y) {
  RECT r{};
  const HWND w = ::GetForegroundWindow();
  if (!w || ::IsIconic(w) || !::GetWindowRect(w, &r)) return false;
  return *x = (r.left + r.right) / 2, *y = (r.top + r.bottom) / 2, true;
}

void wait_no_more(std::jthread& thread) { (void)::CancelSynchronousIo(thread.native_handle()); }

// The session's program may be from before there was a box, with a newer core in it; and to look for what runs a
// module only as the first one is opened would end the session.
bool box_is_here() {
  static HMODULE there = nullptr;
  if (!there) there = ::LoadLibraryExW(L"wasmtime.dll", nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
  return there != nullptr;
}

} // namespace living
