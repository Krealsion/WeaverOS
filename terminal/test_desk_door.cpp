// The desk's door: what comes through it is understood or refused, and what an eye would miss in it is said.

#include "desk_door.hpp"
#include "outside.hpp"

#include <zengine/rehearsal.hpp>

#include <chrono>
#include <thread>

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#endif

using namespace terminal;
using What = Handed::What;

namespace {
std::string put(const std::string& line) { return handed_of(row_of_words({{"put", line}, {"id", "1"}})).wrong; }
/// The far ends, as the program that is given them uses them.
void writes(const Door& d, const std::string& bytes) {
#if defined(_WIN32)
  DWORD n = 0;
  ::WriteFile(reinterpret_cast<HANDLE>(d.far_end(1)), bytes.data(), DWORD(bytes.size()), &n, nullptr);
#else
  (void)!::write(int(d.far_end(1)), bytes.data(), bytes.size());
#endif
}
std::string reads(const Door& d) {
  char bytes[1000];
#if defined(_WIN32)
  DWORD n = 0;
  ::ReadFile(reinterpret_cast<HANDLE>(d.far_end(0)), bytes, sizeof bytes, &n, nullptr);
#else
  const ssize_t n = ::read(int(d.far_end(0)), bytes, sizeof bytes);
#endif
  return std::string(bytes, std::size_t(n));
}
std::vector<std::string> wait_for(Door& d, std::size_t rows) {
  std::vector<std::string> all;
  for (int i = 0; i < 500 && all.size() < rows; ++i) {
    for (std::string& r : d.take()) all.push_back(std::move(r));
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return all;
}
} // namespace

ZEN_TEST("a line that is handed over is taken as it is, with whose it is") {
  const Handed h = handed_of(R"({"put": "take C:\\x y\\field.zip", "id": "7", "from": "vision", "later": [1, {"a": 2}]})");
  ZEN_CHECK(h.what == What::Put && h.wrong.empty() && h.named);
  ZEN_CHECK_SAME(h.lines.front(), "take C:\\x y\\field.zip");
  ZEN_CHECK_SAME(h.id + h.from, "7vision");
  ZEN_CHECK(!handed_of(R"({"put": "status", "id": "1"})").named);
  const Handed odd = handed_of(R"({"put": "status", "id": "1", "from": "vision > "})");
  ZEN_CHECK(odd.named && odd.from.empty());
}

ZEN_TEST("what is no message is nothing, whatever it is") {
  for (const std::string row : {"", "{", "[]", "7", "{\"id\": \"1\"}", "\xff\xfe", "{\"put\""}) ZEN_CHECK(handed_of(row).what == What::Nothing);
  ZEN_CHECK(handed_of(std::string(60'000, '[')).what == What::Nothing);
  ZEN_CHECK(!handed_of(R"({"put": ["status"], "id": "1"})").wrong.empty());
}

ZEN_TEST("a line steers nothing, is one, and is not for root") {
  ZEN_CHECK_SAME(put("status"), "");
  ZEN_CHECK_SAME(put("post ada caf\xc3\xa9 \xf0\x9f\x98\x80 \xd0\xb4\xd0\xb0"), "");
  for (const char* bad : {"", "   ", "a\nb", "a\rb", "a\tb", "a\x1b[2J", "a\x7f", "a\xc2\x9b" "2J", "a\xe2\x80\xa8" "b", "root", " ROOT", "\"root\" x", "desk-is C:\\x", "\xff"}) ZEN_CHECK(!put(bad).empty());
  ZEN_CHECK_SAME(put(std::string(2000, 'x')), "");
  ZEN_CHECK(!put(std::string(2001, 'x')).empty());
  ZEN_CHECK_SAME(put("rooted"), "");
}

ZEN_TEST("what does not show is written out and said, and so is what looks like another letter") {
  ZEN_CHECK_SAME(plain_view("a\xe2\x80\x8b" "b\xc2\xa0" "c\xef\xbb\xbf"), "a<200B>b<00A0>c<FEFF>");
  ZEN_CHECK(odd_in("a\xe2\x80\x8b" "b").find("<200B>") != std::string::npos);
  ZEN_CHECK(odd_in("run C:\\p\xd0\xb0y.exe").find("U+0430") != std::string::npos);
  ZEN_CHECK_SAME(odd_in("post ada \xd0\xb4\xd0\xb0, caf\xc3\xa9 \xe6\x97\xa5\xe6\x9c\xac"), ""); // words of another alphabet are words
}

ZEN_TEST("a path of another PC is found wherever it stands in a line") {
#if defined(_WIN32)
  for (const char* line : {"run \\\\there\\x", "open //there/x", "load a \"\\\\there\\x y\"", "ask @a.b C path=\\\\there\\x", "run \\/there\\x", "open \\\\?\\UNC\\there\\x", "run file://there/x", "run \"\"\\\\there\\x"})
    ZEN_CHECK(!of_another_pc(line).empty());
#endif
  for (const char* line : {"status", "run C:\\x\\y.exe", "open C:/x//y", "post ada see https://github.com/a//b", "post ada this // or that", "load a ..\\b\\c.dll", "C:\\\\x\\\\y"}) ZEN_CHECK_SAME(of_another_pc(line), "");
}

ZEN_TEST("rows go through it both ways, whole, however they are cut") {
  Door d({});
  ZEN_CHECK(d.open());
  writes(d, "{\"a\"");
  writes(d, ": 1}\nsecond\nthi");
  writes(d, "rd\n");
  const auto all = wait_for(d, 3);
  ZEN_CHECK(all.size() == 3 && all[0] == "{\"a\": 1}" && all[1] == "second" && all[2] == "third");
  d.say(row_of_words({{"id", "7"}, {"why", "a \"b\" \\ c\n"}, {"line", "2"}}));
  ZEN_CHECK_SAME(reads(d), "{\"id\": \"7\", \"why\": \"a \\\"b\\\" \\\\ c\\u000a\", \"line\": 2}\n");
}

ZEN_TEST("a program that never reads and one that never ends a row hold nothing up") {
  Door d({});
  const auto began = std::chrono::steady_clock::now();
  for (int i = 0; i < 3000; ++i) d.say(std::string(100, 'x'));
  std::thread flood([&d] { for (int i = 0; i < 9; ++i) writes(d, std::string(10'000, 'x')); });
  for (int i = 0; i < 500 && d.open(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  ZEN_CHECK(!d.open());
  ZEN_CHECK(std::chrono::steady_clock::now() - began < std::chrono::seconds(10));
#if defined(_WIN32)
  while (flood.joinable() && ::WaitForSingleObject(flood.native_handle(), 5) != WAIT_OBJECT_0) ::CancelSynchronousIo(flood.native_handle());
#endif
  flood.join();
}
