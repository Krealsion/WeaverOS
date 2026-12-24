#include "system.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace living {

unsigned long own_number() { return ::GetCurrentProcessId(); }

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

// The session's program may be from before there was a box, with a newer core in it; and to look for what runs a
// module only as the first one is opened would end the session.
bool box_is_here() {
  static HMODULE there = nullptr;
  if (!there) there = ::LoadLibraryExW(L"wasmtime.dll", nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
  return there != nullptr;
}

} // namespace living
