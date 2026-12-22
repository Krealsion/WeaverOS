// living-store's cases: a space on disk, its names, its record, its bounds.
#include "space.hpp"

#include <zengine/rehearsal.hpp>

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using living::store::Spaces;

namespace {
struct Root {
  fs::path dir = fs::temp_directory_path() / "living-store-test";
  Root() { fs::remove_all(dir), fs::create_directories(dir); }
  ~Root() { fs::remove_all(dir); }
};
} // namespace

ZEN_TEST("a value put is got back with its record, and only from its own space") {
  Root r;
  Spaces s(r.dir);
  std::string words;
  ZEN_CHECK(
      s.put("pieces", "shop", "setups/shop", "two\nlines", "view v1", "piece shop", &words));
  const auto f = s.get("pieces", "shop", "setups/shop");
  ZEN_CHECK_SAME(f.state, std::string("found"));
  ZEN_CHECK_SAME(f.value, std::string("two\nlines"));
  ZEN_CHECK_SAME(f.shape, std::string("view v1"));
  ZEN_CHECK_SAME(f.writer, std::string("piece shop"));
  ZEN_CHECK_SAME(s.get("pieces", "field", "setups/shop").state, std::string("absent"));
  ZEN_CHECK_SAME(s.get("guests", "shop", "setups/shop").state, std::string("absent"));
  ZEN_CHECK(s.put("pieces", "shop", "setups/shop", "again", "", "piece shop", &words));
  ZEN_CHECK_SAME(s.get("pieces", "shop", "setups/shop").value, std::string("again"));
  ZEN_CHECK(s.drop("pieces", "shop", "setups/shop", &words));
  ZEN_CHECK_SAME(s.get("pieces", "shop", "setups/shop").state, std::string("absent"));
}

ZEN_TEST("every name on the disk is made by the space, whatever the key says") {
  Root r;
  Spaces s(r.dir);
  std::string words;
  ZEN_CHECK(s.put("pieces", "shop", "../../escape", "x", "", "", &words));
  ZEN_CHECK(s.put("pieces", "shop", "a/b.c d", "y", "", "", &words));
  const fs::path f = s.file_of("pieces", "shop", "../../escape");
  ZEN_CHECK(f.parent_path() == r.dir / "pieces" / "shop");
  ZEN_CHECK(fs::exists(f));
  ZEN_CHECK(!s.put("pieces", "../x", "k", "v", "", "", &words));
  ZEN_CHECK(!s.put("pieces", "shop", "line\nbreak", "v", "", "", &words));
  const auto keys = s.keys("pieces", "shop", "", &words);
  ZEN_CHECK_SAME(keys.size(), 2u);
  ZEN_CHECK_SAME(keys[0], std::string("../../escape"));
  ZEN_CHECK_SAME(keys[1], std::string("a/b.c d"));
  ZEN_CHECK_SAME(s.keys("pieces", "shop", "a/", &words).size(), 1u);
}

ZEN_TEST("keys, and whose they are, differ by case, though Windows makes no difference") {
  Root r;
  Spaces s(r.dir);
  std::string words;
  ZEN_CHECK(s.put("guests", "ada", "Plan", "big", "", "", &words));
  ZEN_CHECK(s.put("guests", "ada", "plan", "small", "", "", &words));
  ZEN_CHECK(s.put("guests", "Ada", "plan", "another's", "", "", &words));
  ZEN_CHECK_SAME(s.get("guests", "ada", "Plan").value, std::string("big"));
  ZEN_CHECK_SAME(s.get("guests", "ada", "plan").value, std::string("small"));
  ZEN_CHECK_SAME(s.get("guests", "Ada", "plan").value, std::string("another's"));
  const auto keys = s.keys("guests", "ada", "", &words);
  ZEN_CHECK_SAME(keys.size(), 2u);
  ZEN_CHECK_SAME(keys[0], std::string("Plan"));
}

ZEN_TEST("a value cut short is said to be unreadable, not given as found") {
  Root r;
  Spaces s(r.dir);
  std::string words;
  ZEN_CHECK(s.put("guests", "linus", "notes", "a whole value", "", "guest linus", &words));
  const fs::path f = s.file_of("guests", "linus", "notes");
  std::string text;
  {
    std::ifstream in(f, std::ios::binary);
    text.assign(std::istreambuf_iterator<char>(in), {});
  }
  std::ofstream(f, std::ios::binary) << text.substr(0, text.size() - 4);
  const auto got = s.get("guests", "linus", "notes");
  ZEN_CHECK_SAME(got.state, std::string("unreadable"));
  ZEN_CHECK(got.value.empty());
  std::ofstream(f, std::ios::binary) << "not a record";
  ZEN_CHECK_SAME(s.get("guests", "linus", "notes").state, std::string("unreadable"));
  ZEN_CHECK(s.drop("guests", "linus", "notes", &words)); // still droppable
}

ZEN_TEST("a put past a bound is refused, and what is kept stays") {
  Root r;
  Spaces s(r.dir, {.key_bytes = 8, .value_bytes = 10, .keys = 2, .space_bytes = 1000});
  std::string words;
  ZEN_CHECK(s.put("pieces", "p", "one", "1", "", "", &words));
  ZEN_CHECK(s.put("pieces", "p", "two", "2", "", "", &words));
  ZEN_CHECK(!s.put("pieces", "p", "three", "3", "", "", &words)); // a third key
  ZEN_CHECK(words.find("2 keys") != std::string::npos);
  // the same key again is not a new one
  ZEN_CHECK(s.put("pieces", "p", "two", "22", "", "", &words));
  ZEN_CHECK(!s.put("pieces", "p", "one", "far too long a value", "", "", &words));
  ZEN_CHECK(!s.put("pieces", "p", "a-much-longer-key", "x", "", "", &words));
  ZEN_CHECK_SAME(s.get("pieces", "p", "one").value, std::string("1"));
  ZEN_CHECK_SAME(s.get("pieces", "p", "two").value, std::string("22"));
}
