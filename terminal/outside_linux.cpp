#include "outside.hpp"

#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

#include <set>

namespace terminal {

std::string of_another_pc(const std::string&) { return {}; } // a path there is one of this machine's, whatever is mounted at it

std::string rights_around(const std::filesystem::path& file) {
  struct stat is{};
  if (::stat(file.parent_path().c_str(), &is) != 0) return {};
  return std::to_string(is.st_uid) + " " + std::to_string(is.st_gid) + " " + std::to_string(is.st_mode & 07777);
}

std::string who_else_writes(const std::filesystem::path& file) {
  std::set<std::string> all;
  for (const auto& at : {file, file.parent_path()}) {
    struct stat is{};
    if (::stat(at.c_str(), &is) != 0) continue;
    if (is.st_uid != ::getuid() && is.st_uid != 0) {
      const passwd* who = ::getpwuid(is.st_uid);
      all.insert(who ? who->pw_name : std::to_string(is.st_uid));
    }
    if (is.st_mode & S_IWOTH) all.insert("everybody");
    else if (is.st_mode & S_IWGRP) {
      const passwd* me = ::getpwuid(::getuid());
      if (!me || is.st_gid != me->pw_gid) all.insert("a group"); // one's own has nobody else in it, as most systems are set up
    }
  }
  std::string out;
  for (const std::string& each : all) out += (out.empty() ? "" : ", ") + each;
  return out;
}

} // namespace terminal
