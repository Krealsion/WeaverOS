#include "for_a_shell.hpp"
#include "keys.hpp"
#include "line_words.hpp"
#include "outside.hpp"

#include <zengine/assets.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <thread>
#include <vector>

#if defined(_WIN32)
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace terminal {

namespace fs = std::filesystem;

namespace {
std::set<std::string> all_of(const std::string& path, char between, const std::vector<std::string>& ends) {
  std::set<std::string> out;
  for (std::size_t at = 0; at <= path.size();) {
    const std::size_t end = std::min(path.find(between, at), path.size());
    const std::string folder = path.substr(at, end - at);
    at = end + 1;
    if (folder.empty() || !of_another_pc("\"" + folder + "\"").empty()) continue; // that one may take long to answer, and would learn of it
    std::error_code bad;
    for (fs::directory_iterator each(zen::detail::path_of(folder), fs::directory_options::skip_permission_denied, bad), over; !bad && each != over; each.increment(bad)) {
      std::string name = zen::detail::utf8(each->path().filename());
      if (ends.empty()) {
        out.insert(std::move(name));
        continue;
      }
      name = small(std::move(name));
      for (const std::string& ending : ends)
        if (name.size() > ending.size() && name.ends_with(ending)) out.insert(name.substr(0, name.size() - ending.size()));
    }
  }
  return out;
}
/// In UTF-8, on Windows too, where a folder of somebody's may be called Ångström.
std::string path_of_programs() {
#if defined(_WIN32)
  std::wstring all(32768, L'\0');
  all.resize(::GetEnvironmentVariableW(L"PATH", all.data(), DWORD(all.size())));
  return zen::detail::utf8(fs::path(all));
#else
  const char* const all = std::getenv("PATH");
  return all ? all : "";
#endif
}
} // namespace

OnPath::OnPath() : _is(std::make_shared<Is>()) {
  // By itself, as a folder of the PATH may be slow; and let go of, so that nobody waits for it when the window closes.
  std::thread([is = _is, path = path_of_programs()] {
    auto all = as_on_linux ? all_of(path, ':', {}) : all_of(path, ';', {".exe", ".com", ".cmd", ".bat"});
    const std::lock_guard lock(is->m);
    is->all = std::move(all);
  }).detach();
}
bool OnPath::has(const std::string& name) const {
  const std::lock_guard lock(_is->m);
  return _is->all.contains(as_on_linux ? name : small(name));
}

} // namespace terminal
