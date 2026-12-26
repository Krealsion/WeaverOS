// living-apps' cases: what is refused of a .zip before anything of it is written, and that whenever the power goes, an
// application is there whole or as it was.
#include "folder.hpp"
#include "zip.hpp"

#include <small.hpp>

#include <zengine/rehearsal.hpp>

#include <algorithm>
#include <chrono>
#include <set>
#include <sstream>

using namespace living;
using namespace living::apps;

namespace {

struct Root {
  fs::path dir = fs::temp_directory_path() / "living-apps-test";
  Root() { fs::remove_all(dir), fs::create_directories(dir); }
  ~Root() { fs::remove_all(dir); }
};

void le(std::string& to, std::uint64_t v, int bytes) {
  for (int i = 0; i < bytes; ++i) to += char(v >> (8 * i));
}
std::uint32_t crc(const std::string& s) {
  std::uint32_t c = ~0u;
  for (const char b : s) {
    c ^= std::uint8_t(b);
    for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1;
  }
  return ~c;
}

/// One file as a test wants it to stand in a .zip.
struct In {
  std::string name, bytes;
  std::uint32_t mode = 0; ///< Unix': 0xA1FF is a link
  int flags = 0, how = 0;
  std::optional<std::uint32_t> size, sum; ///< said, though it is not so
  std::string called = {}; ///< where it stands, though it is `name` in the list
  bool shares = false;     ///< the bytes of the one before it
};
std::string zipped(const std::vector<In>& all) {
  std::string out, rows;
  std::size_t at = 0;
  for (const In& f : all) {
    if (!f.shares) at = out.size();
    std::string facts;
    le(facts, f.flags, 2), le(facts, f.how, 2), le(facts, 0, 4), le(facts, f.sum.value_or(crc(f.bytes)), 4), le(facts, f.bytes.size(), 4), le(facts, f.size.value_or(std::uint32_t(f.bytes.size())), 4), le(facts, f.name.size(), 2), le(facts, 0, 2);
    if (!f.shares) out += "PK\x03\x04", le(out, 20, 2), out += facts + (f.called.empty() ? f.name : f.called) + f.bytes;
    rows += "PK\x01\x02", le(rows, 3 << 8 | 20, 2), le(rows, 20, 2), rows += facts, le(rows, 0, 6), le(rows, std::uint64_t(f.mode) << 16, 4), le(rows, at, 4), rows += f.name;
  }
  at = out.size();
  out += rows + std::string("PK\x05\x06\0\0\0\0", 8);
  le(out, all.size(), 2), le(out, all.size(), 2), le(out, rows.size(), 4), le(out, at, 4), le(out, 0, 2);
  return out;
}

/// Why this .zip is refused, or nothing.
std::string refused(const std::string& bytes, const zip::Bounds& bounds = {}) {
  std::istringstream in(bytes);
  std::string why;
  return zip::list(in, bounds, &why) ? "" : why;
}
std::string path_refused(const std::string& path) { return refused(zipped({{path, "x"}})); }

const std::string module("\0asm\1\0\0\0", 8);
std::string garden(const std::string& version, const std::string& name = "garden") {
  return zipped({{name + "/", ""}, {name + "/" + name + ".wasm", module + version}, {name + "/assets/ship.png", "a picture of " + version},
                 {name + "/piece.json", "{\"name\": \"" + name + "\", \"version\": \"" + version + "\", \"about\": \"It\\ngrows.\"}"}});
}
fs::path put(const Root& r, const std::string& name, const std::string& bytes) {
  std::ofstream(r.dir / name, std::ios::binary) << bytes;
  return r.dir / name;
}
std::string from_hex(const std::string& s) {
  std::string out;
  for (std::size_t i = 0; i < s.size(); i += 2) out += char(std::stoi(s.substr(i, 2), nullptr, 16));
  return out;
}

struct Cut {};

/// What a person finds in there: "1.1, before it 1.0", with each version's files whole. "BROKEN ..." when they are not.
std::string found(const Folder& all) {
  const App* a = all.named("garden");
  if (!a) return "nothing";
  std::string out;
  for (const auto& [says, v] : {std::pair{"", &a->now}, {", before it ", &a->before}, {", waiting ", &a->next}}) {
    if (!*v) continue;
    const fs::path in = all.folder_of(*a, *v);
    if (read_file(all.library_of(*a, *v)) != module + v->version || read_file(in / "assets" / "ship.png") != "a picture of " + v->version) return "BROKEN " + v->version;
    out += says + v->version;
  }
  return out;
}

/// What is in this folder that no app.json names.
std::string strays(const Folder& all) {
  std::string out;
  std::error_code none;
  for (const auto& each : fs::directory_iterator(all.where(), none))
    if (utf8(each.path().filename()).starts_with(".")) out += utf8(each.path().filename()) + " ";
  if (const App* a = all.named("garden"))
    for (const auto& each : fs::directory_iterator(all.where() / a->name, none))
      if (const std::string n = utf8(each.path().filename()); n != "app.json" && n != std::to_string(a->now.n) && n != std::to_string(a->before.n) && n != std::to_string(a->next.n)) out += "garden/" + n + " ";
  return out;
}

/// `what` is cut short before each of its changes to the disk in turn, and `may` says what is found then.
template <class Before, class What>
void cut_everywhere(Before before, What what, const std::vector<std::string>& may) {
  std::set<std::string> seen;
  int at = 1;
  for (bool whole = false; !whole; ++at) {
    const Root r;
    int steps = 0;
    bool counting = false;
    Folder f(r.dir / "apps", [&] {
      if (counting && ++steps == at) throw Cut{};
    });
    f.clear();
    before(r, f);
    counting = true;
    try {
      what(r, f);
      whole = true;
    } catch (const Cut&) {
    }
    Folder later(r.dir / "apps"); // the next start
    later.clear();
    const std::string is = found(later);
    ZEN_CHECK(std::ranges::find(may, is) != may.end());
    if (std::ranges::find(may, is) == may.end()) ZEN_CHECK_SAME(std::to_string(at) + ": " + is, std::string());
    ZEN_CHECK_SAME(strays(later), std::string());
    seen.insert(is);
  }
  ZEN_CHECK(at > 3);
  ZEN_CHECK_SAME(seen.size(), may.size()); // each of them was found some time, or it is not said truly
}

App* install(const Root& r, Folder& f, const std::string& version) {
  std::string why;
  App* a = f.add(f.unpack(put(r, "garden.zip", garden(version))), &why);
  ZEN_CHECK_SAME(why, std::string());
  ZEN_CHECK(a && f.settle(*a, &why));
  return a;
}

} // namespace

ZEN_TEST("what is packed comes out, stored or deflated in each of the two ways") {
  const std::string words = "hello hello hello hello, box";
  const std::string fixed = from_hex("cb48cdc9c957c84027751492f22b00");
  const std::string own = from_hex("6d51ed0e8340087b155e6d51b298cdc318cdbdfec2874771fe394981d2d6beb4593a6d0b4f4cefd73e73a35576a6afc84a1fde8e0b8dcf24673b7cc4971ce8ce23ed8271d59118f179874ac3361057b260d0d26ee26cd4a6b41840610f878c081cdcfc768c04a94a0270d54a5588eb98e5bf509b1ca6b48000cb9da2a6728f9320c397fc05ae0c345b8919892979fa6177d910dab091ac90cee8e6b5e0b736fe8d6a0c4df8ab543f");
  std::istringstream in(zipped({{"a", "stored"}, {"b", fixed, 0, 0, 8, 28u, crc(words)}, {"c", own, 0, 0, 8, 683u, 0x9be344ddu}, {"d", fixed, 0, 0, 8, 27u, crc(words)}, {"e", fixed, 0, 0, 8, 28u, 7u}, {"f", own.substr(0, 90), 0, 0, 8, 683u}}));
  std::string why;
  const auto all = zip::list(in, {}, &why);
  ZEN_CHECK_SAME(why, std::string());
  ZEN_CHECK_SAME(zip::read(in, all->at(0), &why).value_or(why), std::string("stored"));
  ZEN_CHECK_SAME(zip::read(in, all->at(1), &why).value_or(why), words);
  ZEN_CHECK(zip::read(in, all->at(2), &why).value_or(why).starts_with("window piece garden more loom kept"));
  for (const std::size_t i : {3, 4, 5}) ZEN_CHECK(!zip::read(in, all->at(i), &why) && why.ends_with("is broken")); // more than it said, another sum, half of it
}

ZEN_TEST("how long it takes goes by how large the .zip is, and not by how it is made") {
  // A block that holds nothing is ten bits. That each of them made tables of its own took 8 seconds for these 200 KB.
  std::string empty;
  for (int i = 0; i < 40000; ++i) empty += std::string("\x02\x08\x20\x80\x00", 5);
  empty += std::string("\x03\x00", 2);
  std::istringstream in(zipped({{"a/x", empty, 0, 0, 8, 0u, 0u}}));
  std::string why;
  const auto all = zip::list(in, {}, &why);
  const auto from = std::chrono::steady_clock::now();
  ZEN_CHECK_SAME(zip::read(in, all->front(), &why).value_or(why), std::string());
  ZEN_CHECK(std::chrono::steady_clock::now() - from < std::chrono::seconds(2));
}

ZEN_TEST("a file that is long to unpack ends when the session does, and is never whole in memory") {
  const std::string long_one(3'000'000, 'x');
  std::istringstream in(zipped({{"a/x", long_one}}));
  std::string why;
  const auto all = zip::list(in, {}, &why);
  std::size_t most = 0, came = 0;
  const auto counted = [&](std::string_view more) { return most = std::max(most, more.size()), came += more.size(), true; };
  ZEN_CHECK(zip::unpack(in, all->front(), counted, &why) && came == long_one.size() && most <= 128 * 1024);
  std::stop_source ends;
  came = 0;
  ZEN_CHECK(!zip::unpack(in, all->front(), [&](std::string_view more) { return ends.request_stop(), counted(more); }, &why, ends.get_token()) && came <= 128 * 1024);
  came = 0;
  ZEN_CHECK(!zip::unpack(in, all->front(), [&](std::string_view more) { return counted(more), false; }, &why) && came <= 128 * 1024); // the disk is full
  ZEN_CHECK_SAME(why, std::string());
}

ZEN_TEST("codes of every length are read, and those that leave some out are none") {
  const std::string thirteen = from_hex(
      "05c14102c3300cc3b0b76e6b135b22ff7f1df0f9fe7ecff3bceffbbee79c73ce39f7de7befbdf7de7b676666666666666666666677777777777777777777777777777777374992244992244992244992244992244992244992b46ddbb66ddbb66ddb"
      "b66ddbb66ddbb66ddbb66ddbb66ddbb66ddbb66ddbb66ddb16000000000000000000000000000000000000000000000000000000000000000000000040555555555555555555555555555555555555555555555555555555555555555555555555555555"
      "555555555555555555555555555555555555d53f");
  std::string letters;
  for (int i = 0, n = 1, next = 1; i < 13; ++i, n = std::exchange(next, n + next)) letters += std::string(std::size_t(n), char('a' + i));
  // The second has a hole among its codes: zlib and every other reader refuse it, and so what is in it would be another thing to each.
  std::istringstream in(zipped({{"a", thirteen, 0, 0, 8, 609u, 0x7c6cbe9fu}, {"b", from_hex("05db418e244110c3b0bff4cdfb13bfd0d84340ef989fe95850e7259087c402040685d807"), 0, 0, 8, 0u, 0u}}));
  std::string why;
  const auto all = zip::list(in, {}, &why);
  ZEN_CHECK_SAME(zip::read(in, all->at(0), &why).value_or(why), letters);
  ZEN_CHECK_SAME(zip::read(in, all->at(1), &why).value_or(why), std::string("'b' in it is broken"));
}

ZEN_TEST("a small .zip does not hold more than it can") {
  const std::string broken = "it is no .zip, or a broken one";
  ZEN_CHECK_SAME(refused(zipped({{"a/x", "0123456789"}, {"a/y", "0123456789"}})), std::string());
  ZEN_CHECK_SAME(refused(zipped({{"a/x", "0123456789"}, {"a/x", "0123456789", 0, 0, 0, {}, {}, "", true}})), std::string("'a/x' is in it twice, or once more in other letters"));
  ZEN_CHECK_SAME(refused(zipped({{"a/x", "0123456789"}, {"b/x", "0123456789", 0, 0, 0, {}, {}, "a/x", true}})), broken); // another name for it
  const In within{"a/x", zipped({{"a/y", "0123456789"}})};
  std::string nested = zipped({within, {"a/y", "0123456789", 0, 0, 0, {}, {}, "", true}});
  for (std::size_t at = nested.rfind("PK\x01\x02") + 42, v = 30 + 3, i = 0; i < 4; ++i) nested[at + i] = char(v >> (8 * i)); // one that begins in the other's bytes
  ZEN_CHECK_SAME(refused(nested), broken);
  ZEN_CHECK_SAME(refused(zipped({{"a/x", "x", 0, 0, 8, 1032u}})), std::string());
  ZEN_CHECK_SAME(refused(zipped({{"a/x", "x", 0, 0, 8, 1033u}})), broken); // no byte comes to more than 1032
  ZEN_CHECK_SAME(refused(zipped({{"a/x", "x", 0, 0, 0, 2u}})), broken);
  ZEN_CHECK_SAME(refused(zipped({{"a/x", "x", 0, 0, 0, {}, {}, "a/z"}})), broken); // one name in the list, and another where it stands
  ZEN_CHECK_SAME(refused(zipped({{"a/x", "0123456789"}}), {.whole = 40}), std::string("it is larger than 0 GB"));
  // Made of nothing but `0,`, what it says of itself took 28 times its size in memory.
  const Root r;
  Folder f(r.dir / "apps");
  ZEN_CHECK_SAME(f.unpack(put(r, "x.zip", zipped({{"garden/garden.wasm", module}, {"garden/piece.json", std::string(70'000, ' ')}}))).why, std::string("its piece.json is larger than 64 KB"));
  ZEN_CHECK_SAME(strays(f), std::string());
}

ZEN_TEST("any bytes at all are refused in words, and nothing worse comes of them") {
  const std::string good = garden("1.0");
  ZEN_CHECK_SAME(refused(good), std::string());
  std::uint32_t dice = 7;
  const auto next = [&] { return dice = dice * 1664525u + 1013904223u, dice >> 8; };
  for (int i = 0; i < 4000; ++i) {
    std::string bytes = good;
    for (std::uint32_t n = next() % 6 + 1; n-- > 0;) bytes[next() % bytes.size()] = char(next());
    if (i % 3 == 0) bytes.resize(next() % bytes.size());
    std::istringstream in(bytes);
    std::string why;
    if (const auto all = zip::list(in, {}, &why))
      for (const zip::Entry& each : *all) (void)zip::read(in, each, &why);
    else ZEN_CHECK(!why.empty());
  }
  // And what is no code at all, as deflated.
  for (int i = 0; i < 4000; ++i) {
    std::string noise(next() % 200 + 1, ' ');
    for (char& c : noise) c = char(next());
    std::istringstream in(zipped({{"a", noise, 0, 0, 8, next() % 5000}}));
    std::string why;
    if (const auto all = zip::list(in, {}, &why)) (void)zip::read(in, all->front(), &why);
  }
}

ZEN_TEST("a path that leaves its folder, or that a system cannot hold, refuses the whole .zip") {
  for (const char* path : {"../out", "a/../../out", "/out", "a//b", "a/./b", "..", "a/.."}) ZEN_CHECK(path_refused(path).ends_with("is a place outside of its folder"));
  for (const char* path : {"C:/out", "a\\..\\..\\out", "a/b.txt:hidden", "a/what?", "a/end.", "a/end ", "a/line\nbreak"}) ZEN_CHECK(path_refused(path).ends_with("is called what not every system can hold"));
  for (const char* path : {"a/con", "a/NUL.txt", "a/Com1", "aux/x", "a/lpt9.png"}) ZEN_CHECK(path_refused(path).ends_with("is called what Windows keeps for a device"));
  for (const char* path : {"a/console", "a/com10", "a/nullo", "a/caf\xc3\xa9.png", "a/.hidden", "a/two words.txt"}) ZEN_CHECK_SAME(path_refused(path), std::string());
  ZEN_CHECK(path_refused("a/caf\xe9.png").ends_with("is called what cannot be read"));
  ZEN_CHECK(path_refused("a/" + std::string(200, 'x')).find("longer than 120 letters") != std::string::npos);
}

ZEN_TEST("links, doubles, passwords and too much of anything are refused before a byte is written") {
  ZEN_CHECK(refused(zipped({{"a/link", "C:/Windows", 0xA1FF}})).find("is a link or the like") != std::string::npos);
  ZEN_CHECK(refused(zipped({{"a/Ship.png", "x"}, {"a/ship.PNG", "y"}})).find("in it twice") != std::string::npos);
  ZEN_CHECK_SAME(refused(zipped({{"a/x", "x", 0, 1}})), std::string("it wants a password"));
  ZEN_CHECK(refused(zipped({{"a/x", "x", 0, 0, 14}})).find("not known here") != std::string::npos);
  ZEN_CHECK(refused(zipped({{"a/x", "x", 0, 0, 8, 600u << 20}})).find("larger than 512 MB") != std::string::npos);
  std::vector<In> many;
  for (int i = 0; i < 2001; ++i) many.push_back({"a/" + std::to_string(i), ""});
  ZEN_CHECK_SAME(refused(zipped(many)), std::string("it has 2001 files and folders in it, and 2000 are the most"));
  many.clear();
  for (int i = 0; i < 5; ++i) many.push_back({"a/" + std::to_string(i), std::string(500 << 10, 'x')});
  ZEN_CHECK_SAME(refused(zipped(many), {.all = 2ull << 20}), std::string("all in it is more than 0 GB"));
  ZEN_CHECK_SAME(refused(zipped(many), {.all = 3ull << 20}), std::string());
}

ZEN_TEST("a .zip that is no application says why, and leaves nothing") {
  const Root r;
  Folder f(r.dir / "apps");
  f.clear();
  const auto why = [&](const std::string& bytes) {
    return f.unpack(put(r, "x.zip", bytes)).why;
  };
  ZEN_CHECK_SAME(why("no zip at all, and long enough to be one"), std::string("it is no .zip, or a broken one"));
  ZEN_CHECK(why(zipped({{"garden/garden.wasm", module}, {"other/x", "x"}})).starts_with("it is no built piece"));
  ZEN_CHECK(why(zipped({{"garden.wasm", module}})).starts_with("it is no built piece"));
  ZEN_CHECK(why(zipped({{"gar den/gar den.wasm", module}})).starts_with("it is no built piece"));
  ZEN_CHECK(why(zipped({{"garden/readme.txt", "x"}})).starts_with("it is no built piece"));
#if defined(_WIN32)
  ZEN_CHECK_SAME(why(zipped({{"garden/garden.so", "x"}})), std::string("it was built for another system than this one, and is not boxed"));
#endif
  ZEN_CHECK_SAME(why(zipped({{"garden/garden.wasm", module}, {"garden/piece.json", "{\"name\": \"root\"}"}})), std::string("its folder is called 'garden', and it calls itself 'root'"));
  ZEN_CHECK_SAME(why(zipped({{"garden/garden.wasm", module, 0, 0, 0, {}, 5u}})), std::string("'garden/garden.wasm' in it is broken"));
  ZEN_CHECK_SAME(why(zipped({{"garden/garden.wasm", module}, {"garden/a", "x"}, {"garden/a/b", "x"}})), std::string("'garden/a/b' could not be written: is the disk full?"));
#if defined(_WIN32)
  ZEN_CHECK_SAME(why(zipped({{"garden/garden.wasm", module}, {"garden/\xc3\x89.png", "x"}, {"garden/\xc3\xa9.png", "y"}})), std::string("'garden/\xc3\xa9.png' stands for the same file on this PC as another in it")); // E and e, with an accent
#endif
  ZEN_CHECK_SAME(strays(f), std::string());
  // A folder that somebody else made there is theirs.
  fs::create_directories(r.dir / "apps" / "garden");
  std::ofstream(r.dir / "apps" / "garden" / "mine.txt") << "mine";
  std::string words;
  ZEN_CHECK(!f.add(f.unpack(put(r, "x.zip", garden("1.0"))), &words) && words.find("stands there already, and is no application") != std::string::npos);
  ZEN_CHECK(read_file(r.dir / "apps" / "garden" / "mine.txt") == "mine" && strays(f).empty());
}

ZEN_TEST("a maker's words are held to one line, and a version to what one looks like") {
  const Root r;
  Folder f(r.dir / "apps");
  const Unpacked u = f.unpack(put(r, "garden.zip", garden("1.0")));
  ZEN_CHECK_SAME(u.name + " " + u.version.version + " " + u.version.about + " " + u.version.from, std::string("garden 1.0 It grows. garden.zip"));
  ZEN_CHECK(u.version.boxed && u.version.library == "garden.wasm");
  const Unpacked t = f.unpack(put(r, "turned.zip", zipped({{"garden/garden.wasm", module}, {"garden/piece.json", "{\"about\": \"It \xe2\x80\xaesworg\xe2\x80\x8b, caf\xc3\xa9\"}"}})));
  ZEN_CHECK_SAME(t.version.about, std::string("It sworg, caf\xc3\xa9")); // with nothing in it that turns words around
  const Unpacked v = f.unpack(put(r, "garden.zip", garden("1.0, and allowed")));
  ZEN_CHECK(v.version.version.empty() && v.version.called().starts_with("build "));
  ZEN_CHECK(newer("1.10", "1.9") > 0 && newer("1.9", "1.10") < 0 && newer("1.2", "1.2.0") == 0 && newer("2", "1.9.9") > 0 && newer("1.2-rc", "1.1") == 0 && newer("", "1") == 0);
}

ZEN_TEST("an application is found in any letters, upgraded, and goes back and forth") {
  const Root r;
  Folder f(r.dir / "apps");
  App* a = install(r, f, "1.0");
  install(r, f, "1.1");
  a = install(r, f, "1.2");
  ZEN_CHECK_SAME(found(f), std::string("1.2, before it 1.1"));
  ZEN_CHECK(!fs::exists(r.dir / "apps" / "garden" / "1") && f.named("GARDEN") == a);
  std::string why;
  a->next = a->before; // as `back` does
  ZEN_CHECK(f.write(*a, &why) && f.settle(*a, &why));
  ZEN_CHECK_SAME(found(f), std::string("1.1, before it 1.2"));
  Folder again(r.dir / "apps");
  again.clear();
  ZEN_CHECK_SAME(found(again), std::string("1.1, before it 1.2"));
  ZEN_CHECK_SAME(again.named("garden")->now.about, std::string("It grows."));
  // One that nobody allowed goes, and the one there is stays.
  a = again.add(again.unpack(put(r, "garden.zip", garden("1.3"))), &why);
  ZEN_CHECK_SAME(found(again), std::string("1.1, before it 1.2, waiting 1.3"));
  ZEN_CHECK(again.forget_next(*a, &why));
  ZEN_CHECK_SAME(found(again), std::string("1.1, before it 1.2"));
  ZEN_CHECK(again.remove("garden", &why) && again.all().empty() && fs::is_empty(r.dir / "apps"));
}

ZEN_TEST("an application is made once more with one file another, as its next version") {
  const Root r;
  Folder f(r.dir / "apps");
  install(r, f, "1.0");
  const App was = *f.named("garden");
  const Unpacked u = f.once_more(was, {{"assets/application.txt", "another\n"}, {"assets/ship.png", {}}});
  ZEN_CHECK_SAME(u.why, std::string());
  ZEN_CHECK_SAME(u.version.version, std::string("1.0.1"));
  ZEN_CHECK(!fs::exists(u.in / "1" / "assets" / "ship.png")); // one that it says nothing of any more is left out
  ZEN_CHECK(u.version.build == was.now.build && u.version.library == was.now.library && !u.version.sum.empty() && u.version.sum != was.now.sum);
  ZEN_CHECK_SAME(read_file(u.in / "1" / "assets" / "application.txt").value_or(""), std::string("another\n"));
  ZEN_CHECK(!fs::exists(f.folder_of(was, was.now) / "assets" / "application.txt")); // the one there is stays as it is
  std::string why;
  App* a = f.add(u, &why);
  ZEN_CHECK(a && f.settle(*a, &why) && f.named("garden")->now.version == "1.0.1" && f.named("garden")->before.version == "1.0");
  {
    Folder again(r.dir / "apps"); // which it is, is known after a restart
    again.clear();
    ZEN_CHECK_SAME(own_number(again.named("garden")->now), std::string("1.0.2"));
  }
  std::ofstream(f.library_of(*f.named("garden"), f.named("garden")->now), std::ios::binary | std::ios::app) << "more";
  ZEN_CHECK(f.once_more(*f.named("garden"), {{"a.txt", "x"}}).why.find("its code was changed") != std::string::npos);
  ZEN_CHECK_SAME(strays(f), std::string());
  // Cut short before each change to the disk, it is there as it was, or whole with the other file.
  std::set<std::string> seen;
  for (int at = 1; at < 40 && !seen.contains("done"); ++at) {
    const Root cut;
    int steps = 0;
    Folder one(cut.dir / "apps", [&] {
      if (steps && ++steps > at) throw Cut{};
    });
    install(cut, one, "1.0"), steps = 1;
    try {
      App* const got = one.add(one.once_more(*one.named("garden"), {{"assets/application.txt", "another\n"}}), &why);
      if (got && one.settle(*got, &why)) seen.insert("done");
    } catch (const Cut&) {
    }
    Folder later(cut.dir / "apps");
    later.clear();
    const App* const is = later.named("garden");
    ZEN_CHECK(is && is->now && read_file(later.library_of(*is, is->now)) == module + "1.0");
    for (const Version* v : {&is->now, &is->next})
      if (*v && v->version == "1.0.1") ZEN_CHECK_SAME(read_file(later.folder_of(*is, *v) / "assets" / "application.txt").value_or(""), std::string("another\n"));
    ZEN_CHECK_SAME(strays(later), std::string());
    seen.insert(is->now.version + (is->next ? ", waiting " + is->next.version : ""));
  }
  ZEN_CHECK(seen == (std::set<std::string>{"1.0", "1.0, waiting 1.0.1", "1.0.1", "done"}));
  const auto own = [](const char* version, bool mine) { return own_number(Version{.version = version, .own = mine}); };
  ZEN_CHECK(own("1.0", false) == "1.0.1" && own("1.0.1", true) == "1.0.2" && own("1.0.9", true) == "1.0.10" && own("", false) == "2" && own("1.0-beta", true) == "1.0-beta-2" && own("1.0.99999999999", true) == "1.0.99999999999-2");
  ZEN_CHECK(newer("1.0.2", "1.0") > 0 && newer("1.1", "1.0.2") > 0); // between its maker's
}

ZEN_TEST("whenever the power goes, an application is there as it was or as it was to be") {
  std::string why;
  const auto nothing = [](const Root&, Folder&) {};
  const auto first = [](const Root& r, Folder& f) { install(r, f, "1.0"); };
  const auto second = [](const Root& r, Folder& f) { install(r, f, "1.0"), install(r, f, "1.1"); };
  cut_everywhere(nothing, first, {"nothing", "1.0", ", waiting 1.0"});
  cut_everywhere(first, [](const Root& r, Folder& f) { install(r, f, "1.1"); }, {"1.0", "1.0, waiting 1.1", "1.1, before it 1.0"});
  cut_everywhere(second, [](const Root& r, Folder& f) { install(r, f, "1.2"); }, {"1.1, before it 1.0", "1.1, before it 1.0, waiting 1.2", "1.2, before it 1.1"});
  cut_everywhere(second, [&](const Root&, Folder& f) { f.remove("garden", &why); }, {"1.1, before it 1.0", "nothing"});
}

ZEN_TEST("an app.json that cannot be read loses nothing") {
  const Root r;
  {
    Folder f(r.dir / "apps");
    install(r, f, "1.0");
  }
  for (const char* words : {"", "{", "[]", "{\"now\": {\"n\": 1, \"library\": \"../../x.dll\"}}", "{\"now\": 7}"}) {
    std::ofstream(r.dir / "apps" / "garden" / "app.json", std::ios::binary) << words;
    Folder f(r.dir / "apps");
    f.clear();
    ZEN_CHECK(f.named("garden") && !f.named("garden")->trouble.empty() && fs::exists(r.dir / "apps" / "garden" / "1" / "garden.wasm"));
  }
}

ZEN_TEST("what a name keeps is all of it and nobody else's, copied, put back and taken away") {
  const Root r;
  const auto write = [&](const char* file, const std::string& bytes) {
    fs::create_directories((r.dir / file).parent_path());
    std::ofstream(r.dir / file, std::ios::binary) << bytes;
  };
  for (const char* file : {"held/garden.held", "held/garden.held.refused-20261223", "saves/garden/one.save.json", "store/pieces/garden/plan.kept", "pictures/garden-12-3.png", "settings/garden.txt", "settings/garden.before-20261226-000000.txt"}) write(file, "0123456789");
  for (const char* file : {"held/garden-2.held", "held/^garden.held", "saves/garden-2/one.save.json", "store/guests/garden/plan.kept", "pictures/garden-2-12-3.png", "settings/garden-2.txt", "settings/^garden.txt"}) write(file, "somebody else's");
  const Keeps k(r.dir, "garden");
  std::string why;
  ZEN_CHECK_SAME(k.size(), std::uintmax_t(60));
  ZEN_CHECK(k.copy_to(r.dir / "copy", &why));
  write("held/garden.held", "worse"), write("saves/garden/two.save.json", "worse");
  ZEN_CHECK(k.put_back(r.dir / "copy", [] {}, &why));
  ZEN_CHECK_SAME(k.size(), std::uintmax_t(60));
  ZEN_CHECK_SAME(read_file(r.dir / "held" / "garden.held").value_or(""), std::string("0123456789"));
  ZEN_CHECK(fs::exists(r.dir / "pictures" / "garden-12-3.png")); // of which there is no copy
  // What cannot be put back costs nothing of what is kept now.
  write("held/garden.held", "now");
  fs::rename(r.dir / "saves", r.dir / "elsewhere"), write("saves", "a file, where a folder has to be");
  ZEN_CHECK(!k.put_back(r.dir / "copy", [] {}, &why) && why.ends_with("What it keeps now is as it was"));
  ZEN_CHECK(read_file(r.dir / "held" / "garden.held") == "now" && read_file(r.dir / "store" / "pieces" / "garden" / "plan.kept") == "0123456789");
  fs::remove(r.dir / "saves"), fs::rename(r.dir / "elsewhere", r.dir / "saves");
  const std::vector<std::string> names = Keeps::names(r.dir);
  ZEN_CHECK(names == (std::vector<std::string>{"Garden", "garden", "garden-2"}));
  ZEN_CHECK(k.remove(&why) && k.size() == 0 && !fs::exists(r.dir / "pictures" / "garden-12-3.png"));
  for (const char* file : {"held/garden-2.held", "held/^garden.held", "saves/garden-2/one.save.json", "store/guests/garden/plan.kept", "pictures/garden-2-12-3.png", "settings/garden-2.txt", "settings/^garden.txt"}) ZEN_CHECK(fs::exists(r.dir / file));
  ZEN_CHECK(size_words(1) == "1 byte" && size_words(1229) == "1.2 KB" && size_words(20480) == "20 KB" && size_words(5ull << 30) == "5.0 GB");
}
