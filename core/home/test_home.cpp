// Cases for core/home: a session's home told from where a piece's library runs, and the session's
// own copy of a file.
#include "home.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
using namespace living::home;

static int failures = 0;
#define CHECK(x)                                                                                                       \
  do {                                                                                                                 \
    if (!(x)) std::printf("FAILED line %d: %s\n", __LINE__, #x), ++failures;                                           \
  } while (0)

static std::string read(const fs::path& p) {
  std::ifstream in(p);
  return std::string(std::istreambuf_iterator<char>(in), {});
}

int main() {
  // Nothing in the environment for these.
#ifdef _WIN32
  _putenv_s("LIVING_HOME", "");
#else
  unsetenv("LIVING_HOME");
#endif
  CHECK(!own_library().empty());
  CHECK(fs::exists(own_library()));
  CHECK(of(fs::path("C:/s/home/running/field-3.dll")) == fs::path("C:/s/home"));
  CHECK(of(fs::path("C:/s/build/Release/field.dll")).empty()); // not run by a session
  CHECK(of(fs::path()).empty());
  CHECK(here().empty()); // this case is not run from a session's running/

  // The environment wins, where a session says it.
#ifdef _WIN32
  _putenv_s("LIVING_HOME", "C:/said");
#else
  setenv("LIVING_HOME", "C:/said", 1);
#endif
  CHECK(of(fs::path("C:/s/home/running/field-3.dll")) == fs::path("C:/said"));
#ifdef _WIN32
  _putenv_s("LIVING_HOME", "");
#else
  unsetenv("LIVING_HOME");
#endif

  // A session's own copy: none, then made, then kept as the session changed it.
  const fs::path at = fs::temp_directory_path() / "test-living-home";
  fs::remove_all(at);
  fs::create_directories(at / "repo");
  const fs::path repo = at / "repo" / "bar.view";
  std::ofstream(repo) << "row\n";
  const fs::path home = at / "home";
  CHECK(own_file("field", "bar.view", repo, false, home) == repo);       // none kept, none made
  CHECK(own_file("field", "bar.view", repo, false, fs::path()) == repo); // no home
  const fs::path own = own_file("field", "bar.view", repo, true, home);
  CHECK(own == home / "views" / "field" / "bar.view");
  CHECK(read(own) == "row\n");
  std::ofstream(own) << "column\n"; // the session's own, changed there
  CHECK(own_file("field", "bar.view", repo, true, home) == own);
  CHECK(read(own) == "column\n"); // not made again over it
  CHECK(read(repo) == "row\n");   // and the repository's untouched
  fs::remove_all(at);

  if (failures) return std::printf("home: %d failed\n", failures), 1;
  std::printf("home: all passed\n");
  return 0;
}
