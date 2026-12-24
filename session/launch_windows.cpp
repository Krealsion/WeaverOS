#include "launch.hpp"

#include <windows.h>

#include <iterator>

namespace living::launch {

void begin() {}
fs::path own_program() {
  wchar_t self[MAX_PATH * 4];
  ::GetModuleFileNameW(nullptr, self, DWORD(std::size(self)));
  return self;
}
unsigned long own_number() { return ::GetCurrentProcessId(); }
void say(const char* name, const fs::path& words) { ::SetEnvironmentVariableW(fs::path(name).c_str(), words.c_str()); }

std::string Library::open(const fs::path& file) {
  _h = ::LoadLibraryW(file.c_str());
  return _h != nullptr ? std::string() : "Windows error " + std::to_string(::GetLastError());
}
void* Library::find(const char* name) const { return reinterpret_cast<void*>(::GetProcAddress(static_cast<HMODULE>(_h), name)); }
void Library::close() {
  if (_h != nullptr) ::FreeLibrary(static_cast<HMODULE>(_h)), _h = nullptr;
}

bool hold(const fs::path& file) {
  // Held open, and gone with the process.
  return ::CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr) != INVALID_HANDLE_VALUE;
}

namespace {

fs::path crashed_file, running_folder; ///< set before anything is loaded

LONG WINAPI on_crash(EXCEPTION_POINTERS* what) {
  CONTEXT at = *what->ContextRecord;
  for (int i = 0; i < 100; ++i) {
    HMODULE module = nullptr;
    wchar_t name[MAX_PATH * 4];
    if (at.Rip != 0 && ::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                            reinterpret_cast<LPCWSTR>(at.Rip), &module) &&
        ::GetModuleFileNameW(module, name, DWORD(std::size(name))) != 0 && fs::path(name).parent_path() == running_folder) {
      const std::u8string path = fs::path(name).u8string();
      const HANDLE file = ::CreateFileW(crashed_file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
      if (file == INVALID_HANDLE_VALUE) break;
      DWORD wrote = 0;
      (void)::WriteFile(file, path.data(), DWORD(path.size()), &wrote, nullptr);
      (void)::CloseHandle(file);
      // Who did it is known, and it ends here: Windows' error report would hold it for up to half a minute, its windows
      // standing on the screen, before the keeper could start it again.
      (void)::TerminateProcess(::GetCurrentProcess(), what->ExceptionRecord->ExceptionCode);
      break;
    }
    DWORD64 base = 0;
    const PRUNTIME_FUNCTION f = at.Rip != 0 ? ::RtlLookupFunctionEntry(at.Rip, &base, nullptr) : nullptr;
    if (f != nullptr) {
      void* handler = nullptr;
      DWORD64 frame = 0;
      (void)::RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, at.Rip, f, &at, &handler, &frame, nullptr);
    } else { // a leaf, or a call to nowhere: the way back is on top of the stack
      if (::IsBadReadPtr(reinterpret_cast<const void*>(at.Rsp), 8)) break;
      at.Rip = *reinterpret_cast<const DWORD64*>(at.Rsp), at.Rsp += 8;
    }
  }
  return EXCEPTION_CONTINUE_SEARCH;
}

} // namespace

void name_what_brings_it_down(const fs::path& running, const fs::path& crashed) {
  running_folder = running, crashed_file = crashed;
  ::SetUnhandledExceptionFilter(on_crash);
}

} // namespace living::launch
