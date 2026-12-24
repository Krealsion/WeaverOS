#include "launch.hpp"

#include <windows.h>

#include <intrin.h>

#include <cstring>
#include <cwchar>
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

// Three things come to an end here without `on_crash`, and each is heard in its own way. A stack that is used up leaves no
// room to say who did it, so each thread keeps some back. `abort`, which std::terminate and what is thrown and caught by
// nobody lead to, and an argument that the C library refuses, end the process past every handler. The C library is in each
// piece by itself, so no handler of the launcher's is known to it; but it asks Windows whether it can end that way, just
// before it does. What a piece asks there comes by here first. Not heard are a heap that Windows finds broken and a piece
// that calls for that end itself.

namespace {

wchar_t crashed_file[4096], running_folder[4096]; ///< set before anything is loaded; the second with its last `\`

bool of_a_piece(const wchar_t* library) {
  const std::size_t n = std::wcslen(running_folder);
  return n != 0 && ::_wcsnicmp(library, running_folder, n) == 0 && std::wcschr(library + n, L'\\') == nullptr;
}

/// The first library of a piece or weave on the way back from `at`, into `crashed_file`; whether there was one. In a process
/// that is broken: it allocates nothing.
bool name_it(CONTEXT at) {
  for (int i = 0; i < 200; ++i) {
    HMODULE module = nullptr;
    wchar_t name[1100];
    if (at.Rip != 0 && ::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                            reinterpret_cast<LPCWSTR>(at.Rip), &module) &&
        ::GetModuleFileNameW(module, name, DWORD(std::size(name))) != 0 && of_a_piece(name)) {
      char path[4400];
      const int n = ::WideCharToMultiByte(CP_UTF8, 0, name, -1, path, int(sizeof path), nullptr, nullptr);
      const HANDLE file = ::CreateFileW(crashed_file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
      if (file == INVALID_HANDLE_VALUE) return false;
      DWORD wrote = 0;
      if (n > 1) (void)::WriteFile(file, path, DWORD(n - 1), &wrote, nullptr);
      (void)::CloseHandle(file);
      return true;
    }
    DWORD64 base = 0;
    const PRUNTIME_FUNCTION f = at.Rip != 0 ? ::RtlLookupFunctionEntry(at.Rip, &base, nullptr) : nullptr;
    if (f != nullptr) {
      void* handler = nullptr;
      DWORD64 frame = 0;
      (void)::RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, at.Rip, f, &at, &handler, &frame, nullptr);
    } else { // a leaf, or a call to nowhere: the way back is on top of the stack
      if (::IsBadReadPtr(reinterpret_cast<const void*>(at.Rsp), 8)) return false;
      at.Rip = *reinterpret_cast<const DWORD64*>(at.Rsp), at.Rsp += 8;
    }
  }
  return false;
}

/// Who did it is known, and it ends here, with the code it would end with: Windows' error report would hold it for up to half
/// a minute, its windows standing on the screen, before the keeper could start it again.
void end_here(DWORD code) { (void)::TerminateProcess(::GetCurrentProcess(), code); }

LONG WINAPI on_crash(EXCEPTION_POINTERS* what) {
  if (name_it(*what->ContextRecord)) end_here(what->ExceptionRecord->ExceptionCode);
  return EXCEPTION_CONTINUE_SEARCH;
}

/// Whether the end follows where the answer goes: `int 29h` within the next few instructions. The C library asks about
/// each feature there is as a library begins, too, and nobody is to be blamed for that.
bool ends_there(const void* back) {
  const auto* code = static_cast<const unsigned char*>(back);
  for (int i = 0; i < 24; ++i)
    if (code[i] == 0xCD && code[i + 1] == 0x29) return true;
  return false;
}

BOOL WINAPI asked_by_a_piece(DWORD feature) {
  if (feature == PF_FASTFAIL_AVAILABLE && ends_there(_ReturnAddress())) {
    CONTEXT at;
    ::RtlCaptureContext(&at);
    if (name_it(at)) end_here(DWORD(STATUS_STACK_BUFFER_OVERRUN)); // which is what Windows calls that end
  }
  return ::IsProcessorFeaturePresent(feature);
}

/// What this library takes from Windows by that name, it takes from here.
void hear(BYTE* library) {
  const auto* head = reinterpret_cast<const IMAGE_NT_HEADERS*>(library + reinterpret_cast<const IMAGE_DOS_HEADER*>(library)->e_lfanew);
  const IMAGE_DATA_DIRECTORY& takes = head->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
  if (takes.Size == 0) return;
  for (const auto* from = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(library + takes.VirtualAddress); from->Name != 0; ++from) {
    if (from->OriginalFirstThunk == 0) continue;
    const auto* name = reinterpret_cast<const IMAGE_THUNK_DATA*>(library + from->OriginalFirstThunk);
    auto* at = reinterpret_cast<IMAGE_THUNK_DATA*>(library + from->FirstThunk);
    for (; name->u1.AddressOfData != 0; ++name, ++at) {
      if (IMAGE_SNAP_BY_ORDINAL(name->u1.Ordinal) || std::strcmp(reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(library + name->u1.AddressOfData)->Name, "IsProcessorFeaturePresent") != 0) continue;
      DWORD was = 0;
      if (!::VirtualProtect(at, sizeof *at, PAGE_READWRITE, &was)) continue;
      at->u1.Function = reinterpret_cast<ULONGLONG>(&asked_by_a_piece);
      (void)::VirtualProtect(at, sizeof *at, was, &was);
    }
  }
}

// Windows says of each library that it is loaded, before any of its code has run (ntdll, "LdrRegisterDllNotification"). It is
// not promised for every Windows to come: without it these two ways name nobody, as before.
struct Text {
  USHORT size, room;
  const wchar_t* words;
};
struct Loaded {
  ULONG flags;
  const Text *whole, *file;
  void* at;
  ULONG size;
};
void CALLBACK on_library(ULONG why, const Loaded* library, void*) {
  if (why != 1 || library->whole->size / sizeof(wchar_t) >= 1100) return;
  wchar_t name[1100]{};
  std::memcpy(name, library->whole->words, library->whole->size);
  if (of_a_piece(name)) hear(static_cast<BYTE*>(library->at));
}

void NTAPI on_thread(void*, DWORD why, void*) {
  if (why != DLL_THREAD_ATTACH) return;
  ULONG room = 64 * 1024; // of its stack, kept back for `on_crash`
  ULONG_PTR low = 0, high = 0;
  ::GetCurrentThreadStackLimits(&low, &high);
  // Not from one that has little: a graphics driver's threads have 128 KB and use them, and half of it gone ended the session.
  if (high - low >= 8 * ULONG_PTR(room)) (void)::SetThreadStackGuarantee(&room);
}

} // namespace

void name_what_brings_it_down(const fs::path& running, const fs::path& crashed) {
  const std::wstring folder = running.lexically_normal().make_preferred().wstring() + L"\\";
  if (folder.size() >= std::size(running_folder) || crashed.native().size() >= std::size(crashed_file)) return;
  ::wcscpy_s(running_folder, folder.c_str()), ::wcscpy_s(crashed_file, crashed.c_str());
  ::SetUnhandledExceptionFilter(on_crash);
  on_thread(nullptr, DLL_THREAD_ATTACH, nullptr); // this one was there before
  using Register = LONG(NTAPI*)(ULONG, void(CALLBACK*)(ULONG, const Loaded*, void*), void*, void**);
  void* told = nullptr;
  if (const auto tell = reinterpret_cast<Register>(::GetProcAddress(::GetModuleHandleW(L"ntdll.dll"), "LdrRegisterDllNotification"))) (void)tell(0, on_library, nullptr, &told);
}

} // namespace living::launch

// Said to `on_thread` for each thread that begins, whoever begins it.
#pragma comment(linker, "/INCLUDE:_tls_used")
#pragma comment(linker, "/INCLUDE:living_on_thread")
#pragma const_seg(".CRT$XLL")
extern "C" const PIMAGE_TLS_CALLBACK living_on_thread;
extern "C" const PIMAGE_TLS_CALLBACK living_on_thread = living::launch::on_thread;
#pragma const_seg()
