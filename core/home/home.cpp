#include "home.hpp"

#include <cstdlib>
#include <string>
#include <system_error>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace living::home {

namespace fs = std::filesystem;

namespace {
std::string environment(const char* name) {
#ifdef _WIN32
  char* value = nullptr;
  std::size_t size = 0;
  if (_dupenv_s(&value, &size, name) != 0 || value == nullptr) return {};
  std::string out(value);
  std::free(value);
  return out;
#else
  const char* value = std::getenv(name);
  return value ? value : "";
#endif
}
} // namespace

fs::path own_library() {
#ifdef _WIN32
  HMODULE m = nullptr;
  if (!::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&own_library), &m))
    return {};
  std::wstring name(32768, L'\0');
  const DWORD n = ::GetModuleFileNameW(m, name.data(), DWORD(name.size()));
  return n ? fs::path(name.substr(0, n)) : fs::path();
#else
  Dl_info info{};
  return ::dladdr(reinterpret_cast<void*>(&own_library), &info) && info.dli_fname ? fs::path(info.dli_fname) : fs::path();
#endif
}

fs::path of(const fs::path& library) {
  if (const std::string said = environment("LIVING_HOME"); !said.empty()) return fs::path(said);
  if (!library.empty() && library.parent_path().filename() == "running") return library.parent_path().parent_path();
  return {};
}

fs::path here() { return of(own_library()); }

fs::path own_file(const std::string& piece, const std::string& name, const fs::path& repository, bool make,
                  const fs::path& home) {
  if (home.empty()) return repository;
  const fs::path own = home / "views" / piece / name;
  std::error_code no;
  if (!fs::exists(own, no) && make && fs::exists(repository, no)) {
    fs::create_directories(own.parent_path(), no);
    fs::copy_file(repository, own, no);
  }
  return fs::exists(own, no) ? own : repository;
}

} // namespace living::home
