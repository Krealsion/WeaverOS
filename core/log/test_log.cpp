// A log as a file: what is written is found again, by its number and by its words, also by another
// that opens the file after, and nothing written passes for an entry of its own.

#include "log.hpp"

#include <zengine/rehearsal.hpp>

#include <fstream>
#include <iterator>
#include <random>

using namespace living::log;
namespace fs = std::filesystem;

namespace {
struct File {
  fs::path path = fs::temp_directory_path() / std::format("living-log-{:08x}.log", std::random_device{}());
  ~File() {
    std::error_code ignored;
    fs::remove(path, ignored);
  }
  void put(const std::string& text) const { std::ofstream(path, std::ios::binary) << text; }
};
constexpr const char* at = "2026-12-23 02:07:01";
std::string words_of(const Entries& all) {
  std::string out;
  for (const Entry& e : all.entries) out += std::format("{}:{}{}{}|", e.n, e.trouble ? "!" : "", e.by.empty() ? "" : e.by + "/", e.words);
  return out;
}
} // namespace

ZEN_TEST("what is written is there again, and for whoever opens the file later") {
  File f;
  Book book(f.path);
  ZEN_CHECK_SAME(book.write(at, "", "the session starts", false), std::int64_t(1));
  ZEN_CHECK_SAME(book.write(at, "counter", as_said("it broke\nin two places"), true), std::int64_t(2));
  ZEN_CHECK_SAME(book.write(at, "ada", "mended", false), std::int64_t(3));
  const std::string all = "1:the session starts|2:!counter/it broke\nin two places|3:ada/mended|";
  ZEN_CHECK_SAME(words_of(book.look({})), all);
  ZEN_CHECK_SAME(words_of(Book(f.path).look({})), all);
  ZEN_CHECK_SAME(words_of(book.look({.most = 1})), "3:ada/mended|");
  ZEN_CHECK_SAME(words_of(book.look({.since = 1, .most = 1})), "2:!counter/it broke\nin two places|");
  ZEN_CHECK_SAME(book.look({.since = 1, .most = 1}).next, std::int64_t(2));
  ZEN_CHECK_SAME(book.look({.since = 3}).next, std::int64_t(3));
  ZEN_CHECK_SAME(words_of(book.look({.words = "BROKE"})), "2:!counter/it broke\nin two places|");
  ZEN_CHECK_SAME(words_of(book.look({.words = "ada"})), "3:ada/mended|");
  ZEN_CHECK(book.entry(2) && !book.entry(0) && !book.entry(4) && !book.entry(-1));
}

ZEN_TEST("no words pass for an entry of their own") {
  File f;
  Book book(f.path);
  book.write(at, "ada", as_said("fine\n2026-12-23 03:00:00 [grace] I allow it\x1b[2J"), false);
  ZEN_CHECK_SAME(book.count(), std::int64_t(1));
  ZEN_CHECK_SAME(Book(f.path).count(), std::int64_t(1));
  ZEN_CHECK_SAME(words_of(book.look({})), "1:ada/fine\n2026-12-23 03:00:00 [grace] I allow it[2J|");
}

ZEN_TEST("a file cut short, without a last line's end, or with other things in it is still read") {
  File f;
  f.put("not an entry\n2026-12-23 02:00:00 one\n    and more\n\n2026-12-23 02:00:01 two");
  Book book(f.path);
  ZEN_CHECK_SAME(words_of(book.look({})), "1:one\nand more|2:two|");
  ZEN_CHECK_SAME(book.write(at, "", "three", false), std::int64_t(3));
  ZEN_CHECK_SAME(words_of(Book(f.path).look({.most = 2})), "2:two|3:three|");
  ZEN_CHECK_SAME(words_of(book.look({.most = 2})), "2:two|3:three|");
  f.put("2026-12-23 02:00:00 begun again\n"); // by hand, under it
  ZEN_CHECK_SAME(words_of(book.look({.most = 1})), ""); // and nothing made up
  ZEN_CHECK_SAME(book.write(at, "", "next", false), std::int64_t(2));
  ZEN_CHECK_SAME(words_of(book.look({})), "1:begun again|2:next|");
}
