// The files that `open` lays out: what somebody writes into them comes, whole and once; what is written here comes from nobody.
#include "opened.hpp"

#include <zengine/rehearsal.hpp>

#include <atomic>
#include <fstream>
#include <iterator>

using namespace terminal;
namespace fs = std::filesystem;

namespace {
struct Folder {
  fs::path at = fs::temp_directory_path() / std::format("weaveros-opened-{}", std::chrono::steady_clock::now().time_since_epoch().count());
  ~Folder() {
    std::error_code none;
    fs::remove_all(at, none);
  }
};
void write(const fs::path& file, const std::string& words) { std::ofstream(file, std::ios::binary) << words; }
std::string read(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
/// What comes within that time, first of all.
std::vector<std::pair<std::string, std::string>> comes(Opened& o, int ms = 3000) {
  for (int i = 0; i < ms / 10; ++i) {
    if (auto all = o.written(); !all.empty()) return all;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return {};
}
using V = std::vector<std::pair<std::string, std::string>>;
} // namespace

ZEN_TEST("what somebody writes into it comes, whole and once") {
  const Folder f;
  std::atomic<int> news = 0;
  Opened o(f.at, [&] { ++news; });
  std::string why;
  const fs::path file = o.lay({"garden", "1.0", "Five plants\n", "out of this"}, &why);
  ZEN_CHECK_SAME(read(file), std::string("Five plants\n"));
  ZEN_CHECK(read(f.at / "garden" / "garden.from") == "out of this" && read(f.at / "garden" / "garden.handed") == "garden\n1.0\ntheirs\n");
  ZEN_CHECK(comes(o, 500).empty() && news == 0); // nobody has written yet
  write(file, "Six plants\n");
  ZEN_CHECK(comes(o) == (V{{"garden", "Six plants\n"}}) && news == 1);
  ZEN_CHECK(comes(o, 500).empty());
  write(file, "\xef\xbb\xbfSix plants\r\n\r\n"); // another way to write the same
  ZEN_CHECK(comes(o, 500).empty());
  write(file, "\xef\xbb\xbfSeven plants\r\nand a gate\r\n");
  ZEN_CHECK(comes(o) == (V{{"garden", "Seven plants\nand a gate\n"}})); // as a text has its rows
}

ZEN_TEST("a file that is emptied first and then written comes when it stands still") {
  const Folder f;
  Opened o(f.at, [] {});
  std::string why;
  const fs::path file = o.lay({"garden", "1.0", "Five plants\n", ""}, &why);
  write(file, "");
  std::string all;
  int pauses = 0; // on a busy PC this stands still for longer than anybody waits, and half of it is what lies there then
  auto last_row = std::chrono::steady_clock::now();
  for (int i = 0; i < 40; ++i) { // closed after each, as Windows says how large a file is only then
    std::ofstream(file, std::ios::binary | std::ios::app) << "a row that is long enough\n";
    all += "a row that is long enough\n", std::this_thread::sleep_for(std::chrono::milliseconds(20));
    pauses += std::exchange(last_row, std::chrono::steady_clock::now()) + std::chrono::milliseconds(100) < last_row;
  }
  V last;
  int came = 0;
  for (V now; !(now = comes(o, 700)).empty(); ++came) last = now;
  ZEN_CHECK(last == (V{{"garden", all}}));
  ZEN_CHECK(came <= 1 + pauses); // and not each part of it on its way
  ZEN_CHECK(!fs::exists(f.at / "garden" / "garden.from")); // nobody said what it was made out of
}

ZEN_TEST("the text to go back to is the one from before the first change, until it is kept") {
  const Folder f;
  std::string why;
  {
    Opened o(f.at, [] {});
    const fs::path file = o.lay({"garden", "1.0", "Five\n", ""}, &why);
    write(file, "Six\n");
    ZEN_CHECK(comes(o).size() == 1);
    write(file, "Six, and a row that it fell over\n");
    ZEN_CHECK(comes(o).size() == 1);
    (void)o.lay({"garden", "1.0", "Six\n", "", false, true}, &why); // `open garden` once more: it runs by the one before
    ZEN_CHECK_SAME(read(file), std::string("Six\n"));
    ZEN_CHECK_SAME(o.before("garden").value_or(""), std::string("Five\n"));
  }
  Opened o(f.at, [] {}); // another terminal
  ZEN_CHECK_SAME(o.before("garden").value_or(""), std::string("Five\n"));
  ZEN_CHECK(comes(o, 400).empty()); // what stood there as it began is no news
  write(f.at / "garden" / "garden.txt", "Seven\n");
  ZEN_CHECK(comes(o) == (V{{"garden", "Seven\n"}}));
  o.settled("garden");
  ZEN_CHECK_SAME(o.before("garden").value_or(""), std::string("Seven\n"));
  ZEN_CHECK(o.put("garden", "Five\n") && comes(o, 500).empty() && read(f.at / "garden" / "garden.txt") == "Five\n"); // written here, and by nobody
  (void)o.lay({"garden", "2.0", "Theirs\n", "", true}, &why); // another text runs by now, and that is the one to go back to
  ZEN_CHECK(o.before("garden") == "Theirs\n" && read(f.at / "garden" / "garden.handed") == "garden\n2.0\n");
  ZEN_CHECK(!o.before("nobody") && !o.put("nobody", "x"));
}
