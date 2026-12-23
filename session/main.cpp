// living-session: the launcher. It holds the process, and the session runs in a core it loads,
// `living-core.dll`, with its Loom inside (core_api.h). Asked to give way to a new core, the running
// one puts down what every piece and weave keeps; the launcher ends it, loads the new one and opens
// it, and each comes back with what it kept. The process and its keeper go on; the session's code and
// its Loom are new. A new core that cannot be loaded or opened gives way to the one before.
//
//   living-session --home <folder> [--headless] [--sound] [--developer] [--alone] [--after <seconds>]
//                  [--core <library>]

#include "core_api.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct CoreImage {
  HMODULE module = nullptr;
  fs::path copy; ///< the copy it was loaded from: Windows holds a loaded image
  LivingCoreOpenFn open = nullptr;
  LivingCoreRunFn run = nullptr;
  LivingCoreNextFn next = nullptr;
  LivingCoreCloseFn close = nullptr;

  void unload() {
    if (module != nullptr) ::FreeLibrary(module), module = nullptr;
    std::error_code ignored;
    if (!copy.empty()) fs::remove(copy, ignored);
  }
};

/// Load the core at `source` from a fresh copy in `<home>/core`.
bool load_core(const fs::path& source, const fs::path& home, int n, CoreImage* out, std::string* why) {
  std::error_code bad;
  fs::create_directories(home / "core", bad);
  out->copy = home / "core" / ("core-" + std::to_string(::GetCurrentProcessId()) + "-" + std::to_string(n) + ".dll");
  fs::copy_file(source, out->copy, fs::copy_options::overwrite_existing, bad);
  if (bad) return *why = "the core could not be copied from " + source.string() + ": " + bad.message(), false;
  // For its status: which core it is. Said before it is loaded, as it reads this when it is.
  ::SetEnvironmentVariableW(L"LIVING_SESSION_CORE", source.wstring().c_str());
  out->module = ::LoadLibraryW(out->copy.wstring().c_str());
  if (out->module == nullptr)
    return *why = "the core at " + source.string() + " could not be loaded (Windows error " +
                  std::to_string(::GetLastError()) + ")",
           false;
  const auto get = [&](const char* name) { return ::GetProcAddress(out->module, name); };
  const auto api = reinterpret_cast<LivingCoreApiFn>(get("living_core_api"));
  out->open = reinterpret_cast<LivingCoreOpenFn>(get("living_core_open"));
  out->run = reinterpret_cast<LivingCoreRunFn>(get("living_core_run"));
  out->next = reinterpret_cast<LivingCoreNextFn>(get("living_core_next"));
  out->close = reinterpret_cast<LivingCoreCloseFn>(get("living_core_close"));
  if (!api || api() != LIVING_CORE_API_VERSION || !out->open || !out->run || !out->next || !out->close) {
    out->unload();
    return *why = source.string() + " is not a session core this launcher can run", false;
  }
  return true;
}

fs::path crashed_file, running_folder; ///< set before anything is loaded

/// What the process does as it goes down: the walk back through what was running finds the first library
/// of a piece or weave, whose copy runs from `<home>/running`, and writes its path to `<home>/crashed`,
/// where the next start reads it. It says nothing when it cannot tell.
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

/// Whether `home` may be a session's: not there yet, empty, or one already. A session keeps its house
/// in order, and that is not to be done to somebody's documents.
bool may_be_home(const fs::path& home) {
  std::error_code bad;
  return !fs::exists(home, bad) || fs::is_empty(home, bad) || fs::exists(home / "guests.json", bad) ||
         fs::exists(home / "keeper.py", bad) || fs::exists(home / "weaveros-keeper.exe", bad);
}

} // namespace

int main(int argc, char** argv) {
  fs::path home = fs::current_path();
  fs::path core_source;
  std::vector<char*> args{argv[0]};
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--core" && i + 1 < argc) {
      core_source = fs::absolute(argv[++i]);
    } else {
      if (a == "--home" && i + 1 < argc) home = fs::absolute(argv[i + 1]);
      args.push_back(argv[i]);
    }
  }
  if (core_source.empty()) {
    wchar_t self[MAX_PATH * 4];
    ::GetModuleFileNameW(nullptr, self, DWORD(std::size(self)));
    core_source = fs::path(self).parent_path() / "living-core.dll";
  }

  if (!may_be_home(home))
    return std::fprintf(stderr, "living-session: %s holds something, and is no session's home: name another folder with --home\n",
                        home.string().c_str()), 1;
  std::error_code bad;
  fs::create_directories(home, bad);
  // One session a home: a second would write over what the first keeps. Held open, and gone with the process.
  const HANDLE mine = ::CreateFileW((home / "session.lock").c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                                    FILE_FLAG_DELETE_ON_CLOSE, nullptr);
  if (mine == INVALID_HANDLE_VALUE)
    return std::fprintf(stderr, "living-session: a session runs in %s already\n", home.string().c_str()), 1;
  // What a session that was killed left behind; nothing holds it now.
  for (const auto& old : fs::directory_iterator(home / "core", bad))
    if (old.path().extension() == ".dll") fs::remove(old.path(), bad);
  crashed_file = home / "crashed", running_folder = home / "running";
  ::SetUnhandledExceptionFilter(on_crash);

  // When the process started, for every core's status: a core is new at each hand-over.
  {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_s(&tm, &t);
    char at[32];
    std::strftime(at, sizeof at, "%Y-%m-%d %H:%M:%S", &tm);
    _putenv_s("LIVING_SESSION_SINCE", at);
  }

  CoreImage core;
  std::string why;
  int n = 0;
  if (!load_core(core_source, home, ++n, &core, &why)) return std::fprintf(stderr, "living-session: %s\n", why.c_str()), 1;
  fs::path previous_source; ///< the core before this one, until this one has opened
  for (;;) {
    int code = 1;
    void* session = core.open(int(args.size()), args.data(), &code);
    if (session == nullptr && !previous_source.empty()) {
      std::fprintf(stderr, "living-session: the new core did not open; the one before it is back\n");
      core.unload();
      core_source = previous_source;
      if (!load_core(core_source, home, ++n, &core, &why))
        return std::fprintf(stderr, "living-session: %s\n", why.c_str()), 1;
      session = core.open(int(args.size()), args.data(), &code);
    }
    previous_source.clear();
    if (session == nullptr) return core.unload(), code;

    code = core.run(session);
    if (code != LIVING_CORE_HANDING_OVER) {
      core.close(session);
      core.unload();
      return code;
    }
    const std::string next = core.next(session);
    core.close(session);
    core.unload();
    previous_source = core_source;
    core_source = fs::path(std::u8string(next.begin(), next.end()));
    if (!load_core(core_source, home, ++n, &core, &why)) {
      std::fprintf(stderr, "living-session: %s; the one before it is back\n", why.c_str());
      core_source = std::exchange(previous_source, {});
      if (!load_core(core_source, home, ++n, &core, &why))
        return std::fprintf(stderr, "living-session: %s\n", why.c_str()), 1;
    }
  }
}
