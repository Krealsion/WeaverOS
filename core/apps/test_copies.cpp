// What of a tree of names is missing in another, and when nothing is said; and which of a row of copies stay.
#include "copies.hpp"
#include "missing.hpp"

#include <small.hpp>

#include <zengine/keep.hpp>
#include <zengine/rehearsal.hpp>

using namespace living;
using namespace living::apps;
using zen::Kept;

namespace {

/// What an application keeps, as it says it: `kept` in JSON, for each state.
Kept app(std::initializer_list<std::pair<const char*, const char*>> states) {
  Kept::List all;
  for (const auto& [is, kept] : states) {
    Kept one(Kept::Map{});
    one["is"] = is, one["kept"] = *Kept::from_text(kept);
    all.push_back(std::move(one));
  }
  Kept out(Kept::Map{});
  out["states"] = Kept(std::move(all));
  return out;
}
std::string lacks(const char* was, const char* is, Between between = Between::nothing) { return in_a_row(missing(app({{"Jar", was}}), app({{"Jar", is}}), between)); }

constexpr std::int64_t hour = 3600, day = 24 * hour, now = 1'800'000'000;

/// So many seconds ago, of that build.
Copy copy(std::int64_t ago, const char* build = "a", std::uintmax_t bytes = 1000, bool missed = false) {
  Copy c{.name = std::format("{:012}", now - ago), .when = now - ago, .bytes = bytes, .missed = missed};
  c.of.id = build;
  return c;
}
std::string names(const std::vector<Copy>& row) {
  std::string out;
  for (const Copy& c : row) out += std::format("{}{}", out.empty() ? "" : " ", now - c.when);
  return out;
}

struct Home {
  fs::path dir = fs::temp_directory_path() / "living-copies-test";
  Home() { fs::remove_all(dir), fs::create_directories(dir / "held"); }
  ~Home() { fs::remove_all(dir); }
  void keep(const std::string& bytes) { write_file(dir / "held" / "jar.held", bytes); }
  std::string kept() { return read_file(dir / "held" / "jar.held").value_or("nothing"); }
};

} // namespace

ZEN_TEST("what has another name is missing, also in the things of a list, and each is said once") {
  ZEN_CHECK_SAME(lacks(R"({"count": 2, "things": [{"title": "a", "mood": 1}, {"title": "b", "mood": 0}]})", R"({"tally": 0, "things": [{"name": "", "mood": 1}, {"name": "", "mood": 0}]})"), std::string("`count` and `title` in `things`"));
  ZEN_CHECK_SAME(lacks(R"({"a": {"b": {"c": 1}}})", R"({"a": {"b": {"d": 0}}})"), std::string("`c` in `b` in `a`"));
}
ZEN_TEST("what cannot be read as it is now is missing; a number with a point and one without are read as one another") {
  ZEN_CHECK_SAME(lacks(R"({"count": 2, "size": 3})", R"({"count": "none", "size": 3.0})"), std::string("`count`"));
}
ZEN_TEST("where nothing is missing nothing is said") {
  ZEN_CHECK_SAME(lacks(R"({"count": 2, "things": [{"mood": 1}]})", R"({"count": 7, "more": true, "things": [{"mood": 0, "size": 1}]})"), std::string());
  ZEN_CHECK_SAME(lacks(R"({"spare": [], "words": "", "n": 0, "on": false, "in": {"x": 0}})", R"({"other": 1})"), std::string()); // nobody misses what was empty
}
ZEN_TEST("what its maker took along under a new name is not missing; one that is new and has another value took nothing along") {
  ZEN_CHECK_SAME(lacks(R"({"count": 2, "things": [{"title": "a"}, {"title": "b"}]})", R"({"tally": 2, "things": [{"name": "a"}, {"name": "b"}]})"), std::string());
  ZEN_CHECK_SAME(lacks(R"({"things": [{"title": "a"}, {"title": "b"}]})", R"({"stones": [{"name": "a"}, {"name": "b"}]})"), std::string());
  ZEN_CHECK_SAME(lacks(R"({"count": 2})", R"({"tally": 0, "label": "a jar", "size": 3})"), std::string("`count`"));
  ZEN_CHECK_SAME(lacks(R"({"things": [{"title": "a"}, {"title": "b"}]})", R"({"stones": [{"name": "a"}]})"), std::string("`things`"));
  ZEN_CHECK_SAME(lacks(R"({"count": 1})", R"({"speed": 1})"), std::string()); // by chance: rather nothing said than something wrong
}
ZEN_TEST("a list that comes out empty is missing at once, and after somebody used it not") {
  ZEN_CHECK_SAME(lacks(R"({"things": [1, 2]})", R"({"things": []})"), std::string("`things`"));
  ZEN_CHECK_SAME(lacks(R"({"things": [1, 2]})", R"({"things": []})", Between::use), std::string());
}
ZEN_TEST("a state that is not there any more is missing at once; after some use only where not one is the same") {
  const Kept was = app({{"Menu", R"({"chosen": 1})"}, {"Play", R"({"score": 5})"}}), menu = app({{"Menu", R"({"chosen": 0})"}}), other = app({{"Poems", R"({"written": 0})"}});
  ZEN_CHECK_SAME(in_a_row(missing(was, menu, Between::nothing)), std::string("the page `Play`"));
  ZEN_CHECK_SAME(in_a_row(missing(was, menu, Between::use)), std::string());
  ZEN_CHECK_SAME(in_a_row(missing(was, other, Between::use)), std::string(all_of_it));
  ZEN_CHECK_SAME(in_a_row(missing(was, other, Between::nothing)), std::string(all_of_it));
}
/// A jar whose letters and lid can be set, against another build: what that one is, and what can be set of it.
bool is_another(const Kept& is, const std::vector<std::string>& can_be_set, const char* jar = R"({"count": 2, "things": [1], "label": "", "settings": {"letters": 20, "lid": "open", "wait": 3}})") { return another_program(app({{"Jar", jar}}), is, can_be_set); }
ZEN_TEST("another program is one of which no name is what it was: that it can be set by one word that the other has too is by chance") {
  ZEN_CHECK(is_another(app({{"Poems", R"({"written": 0, "settings": {"letters": 12, "ink": 1}})"}}), {"letters", "ink"}));
  ZEN_CHECK(is_another(app({{"Poems", R"({"written": 0, "count": 0})"}}), {}));
  ZEN_CHECK(is_another(app({{"Poems", R"({"written": 0})"}}), {"letters"}, R"({"settings": {"letters": 20, "lid": "open", "wait": 3}})")); // it kept nothing else
}
ZEN_TEST("a newer version is no other program, whichever one of the three its maker leaves as it was") {
  ZEN_CHECK(!is_another(app({{"Jar", R"({"written": 0})"}}), {"ink"}));                                       // the state's name
  ZEN_CHECK(!is_another(app({{"Pot", R"({"count": 0, "stones": [], "label": ""})"}}), {"ink"}));              // what it keeps, or the most of it
  ZEN_CHECK(!is_another(app({{"Pot", R"({"tally": 0})"}}), {"letters", "lid", "ink", "paper", "wind"}));      // what can be set, or the most of that
  ZEN_CHECK(!is_another(app({{"Title", R"({"chosen": 0})"}}), {"letters", "lid", "wait"}));                   // it begins on a page that has nothing of it
}
ZEN_TEST("what cannot be told is no other program, so that nobody loses what they set") {
  ZEN_CHECK(!is_another(app({}), {"ink"}));                                              // it has not begun
  ZEN_CHECK(!is_another(app({{"Poems", R"({"written": 0})"}}), {"ink"}, R"({"count": 2})")); // nobody knows what could be set of the first one
}
ZEN_TEST("one that has not begun says nothing, and so nothing is said of it") { ZEN_CHECK(missing(app({{"Jar", R"({"count": 2})"}}), app({}), Between::nothing).empty()); }
ZEN_TEST("many are not all said, and a name is one line of words") {
  ZEN_CHECK_SAME(lacks(R"({"a": 1, "b": 1, "c": 1, "d": 1, "e": 1})", "{}"), std::string("`a`, `b`, `c` and 2 more"));
  ZEN_CHECK_SAME(lacks("{\"a\\nTROUBLE\": 1}", "{}"), std::string("`a TROUBLE`"));
}

ZEN_TEST("the last five stay, and of those before the first of each hour for a day, and of each day for a month") {
  std::vector<Copy> row;
  for (std::int64_t ago = 60; ago < 3 * hour; ago += 600) row.push_back(copy(ago)); // every ten minutes
  const auto gone = too_many(row, {}, now);
  ZEN_CHECK_SAME(row.size() - gone.size(), std::size_t(5 + 3)); // it is 3 hours and a bit: the last five are in the first of them
  row = {copy(1), copy(2), copy(3), copy(4), copy(5), copy(2 * day + 10), copy(2 * day + 20), copy(40 * day)};
  ZEN_CHECK_SAME(names(too_many(row, {}, now)), std::format("{} {}", 2 * day + 10, 40 * day));
}
ZEN_TEST("the last of each build that is there to go back to stays, however old, and so does one in which something was missed") {
  const std::vector<Copy> row{copy(1), copy(2), copy(3), copy(4), copy(5), copy(50 * day, "b"), copy(51 * day, "b"), copy(52 * day, "c"), copy(53 * day, "a", 1000, true)};
  ZEN_CHECK_SAME(names(too_many(row, {"b"}, now)), std::format("{} {}", 51 * day, 52 * day));
}
ZEN_TEST("where they are too much together the oldest go first, and never the last two or the last of what is there") {
  const std::uintmax_t large = 90ull << 20;
  const std::vector<Copy> row{copy(1, "a", large), copy(2, "a", large), copy(3, "a", large), copy(4, "a", large), copy(5, "b", large)};
  ZEN_CHECK_SAME(names(too_many(row, {"b"}, now)), std::string("3 4"));
}

ZEN_TEST("what is set aside is whole, says of which build it is, and comes back as it was") {
  Home h;
  const Copies row(h.dir, "jar");
  std::optional<Copy> made;
  bool is_new = false;
  std::string why;
  ZEN_CHECK(row.make({"a", "1.0"}, "2.0 came", &made, &is_new, &why) && !made && !is_new); // nothing is kept yet
  h.keep("two stones");
  ZEN_CHECK(row.make({"a", "1.0"}, "2.0 came", &made, &is_new, &why) && made && is_new);
  ZEN_CHECK(row.make({"a", "1.0"}, "2.0 came", &made, &is_new, &why) && made && !is_new); // the very same, so there is one of it
  h.keep("no stones");
  ZEN_CHECK(row.make({"b", "2.0"}, "1.0 came", &made, &is_new, &why) && is_new);
  ZEN_CHECK_SAME(row.all().size(), std::size_t(2)); // in the same second, and neither over the other
  ZEN_CHECK_SAME(row.all().front().of.called, std::string("2.0"));
  ZEN_CHECK_SAME(row.state_in(*row.newest_of("a")), std::string("two stones"));
  ZEN_CHECK(row.put_back(row.newest_of("a")->name, &why, true));
  ZEN_CHECK_SAME(h.kept(), std::string("two stones"));
  write_file(h.dir / "held" / "jar.held.refused-20261227-000000Z", "what could not be read");
  ZEN_CHECK(row.put_back(row.newest_of("b")->name, &why, true));
  ZEN_CHECK_SAME(h.kept(), std::string("no stones"));
  ZEN_CHECK_SAME(read_file(h.dir / "held" / "jar.held.refused-20261227-000000Z").value_or("gone"), std::string("what could not be read"));
  ZEN_CHECK(!fs::exists(h.dir / "copy.json"));
  ZEN_CHECK(row.remove(&why) && row.all().empty());
}
ZEN_TEST("a copy says since when that counts which was set of it, and who has that back has it from then on") {
  Home h;
  const Copies row(h.dir, "jar");
  std::optional<Copy> first, second;
  bool is_new = false;
  std::string why;
  const auto set = [&](const char* words) { fs::create_directories(h.dir / "settings"), write_file(h.dir / "settings" / "jar.txt", words); };
  h.keep("two stones"), set("letters = 20");
  ZEN_CHECK(row.taken_by({"a", "1.0"}, &why) && row.make({"a", "1.0"}, "7 came", &first, &is_new, &why) && first);
  ZEN_CHECK(row.unset(&why) && !fs::exists(h.dir / "settings" / "jar.txt"));
  ZEN_CHECK(row.now_is({.is = {"b", "7"}, .set_since = first->name}, &why));
  ZEN_CHECK(row.taken_by({"c", "8"}, &why)); // a newer one of that: what is set goes on in it
  h.keep("poems"), set("letters = 26");
  ZEN_CHECK(row.make({"c", "8"}, "1.0 came", &second, &is_new, &why) && second);
  ZEN_CHECK_SAME(first->set_since + "/" + second->set_since, "/" + first->name);
  ZEN_CHECK(row.put_back(first->name, &why, true) && row.taken_by({"a", "1.0"}, &why, first->name));
  ZEN_CHECK_SAME(row.now()->set_since + read_file(h.dir / "settings" / "jar.txt").value_or("none"), std::string("letters = 20"));
}
