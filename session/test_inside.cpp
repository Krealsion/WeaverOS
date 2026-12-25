// What an application keeps, read and written by a person. The tree is somebody else's words, so most of these lie.
#include "inside.hpp"

#include <zengine/rehearsal.hpp>

#include <algorithm>
#include <set>

using namespace living;
using namespace living::inside;
using zen::Kept;

namespace {

Kept group(std::vector<std::pair<std::string, Kept>> parts) {
  Kept::Map out;
  for (auto& p : parts) out.push_back(std::move(p));
  return Kept(std::move(out));
}
Kept state(Kept kept, Kept may = {}, const char* is = "Garden") {
  std::vector<std::pair<std::string, Kept>> all{{"is", Kept(is)}, {"kept", std::move(kept)}};
  if (may.is_list()) all.emplace_back("may", std::move(may));
  return group(std::move(all));
}
Kept game(std::vector<Kept> states) { return group({{"states", Kept(Kept::List(states.begin(), states.end()))}}); }
Fields seen(const Kept& all, bool person = true) {
  return fields_of(all, person, [](const std::string& path) { return path == "watered" ? "ada" : ""; });
}
const msg::LiveField* at(const Fields& f, const std::string& path) {
  const auto is = std::ranges::find(f.all, path, &msg::LiveField::path);
  return is == f.all.end() ? nullptr : &*is;
}
std::string said(const Kept& is, const std::string& words, const std::optional<Limits>& may = {}) {
  std::string why;
  const auto got = read_as(is, words, may, &why);
  return got ? "is " + written(*got) : why;
}
Kept garden() {
  Kept plants(Kept::List{group({{"kind", Kept(3)}, {"grown", Kept(1)}})});
  return group({{"plants", plants}, {"watered", Kept(0)}, {"rain", Kept(0.25)}, {"dry", Kept(false)}, {"note", Kept("hello")},
                {"sky", group({{"red", Kept(58)}, {"green", Kept(123)}, {"blue", Kept(213)}, {"alpha", Kept(255)}})}});
}
Kept limits() {
  return Kept(Kept::List{group({{"path", Kept("plants/*/kind")}, {"one_of", Kept(Kept::List{Kept("Daisy"), Kept("Tulip"), Kept("Sunflower"), Kept("Poppy")})}}),
                         group({{"path", Kept("plants/*/grown")}, {"between", Kept(true)}, {"low", Kept(0.0)}, {"high", Kept(4.0)}}),
                         group({{"path", Kept("dry")}, {"read", Kept(true)}}),
                         group({{"path", Kept("note")}, {"one_of", Kept(Kept::List{Kept("hello"), Kept("bye")})}})});
}

} // namespace

ZEN_TEST("fields have their names, kinds and values") {
  const Fields f = seen(game({state(garden())}));
  ZEN_CHECK(at(f, "plants") && at(f, "plants")->kind == "list" && at(f, "plants/0/kind")->value == "3" && at(f, "plants/0/kind")->deep == 2);
  ZEN_CHECK(at(f, "watered")->kind == "whole number" && at(f, "watered")->by == "ada" && !at(f, "watered")->fixed);
  ZEN_CHECK(at(f, "rain")->kind == "number" && at(f, "rain")->value == "0.25");
  ZEN_CHECK(at(f, "dry")->kind == "yes or no" && at(f, "note")->kind == "words" && at(f, "note")->value == "hello");
  ZEN_CHECK(at(f, "sky")->kind == "colour" && at(f, "sky")->value == "#3a7bd5" && !at(f, "sky/red"));
}

ZEN_TEST("who is no person hears what there is, and not what stands in it") {
  const Fields f = seen(game({state(garden(), limits())}), false);
  ZEN_CHECK(at(f, "note") && at(f, "note")->kind == "words");
  for (const msg::LiveField& each : f.all) ZEN_CHECK(each.value.empty() || each.kind == "list" || each.kind == "group");
}

ZEN_TEST("what is written is read by the kind of what stands there") {
  ZEN_CHECK_SAME(said(Kept(3), "7"), "is 7");
  ZEN_CHECK_SAME(said(Kept(3), "-7"), "is -7");
  for (const char* no : {"", "7 ", "7.5", "0x7", "+7", "many", "7\n8"}) ZEN_CHECK(said(Kept(3), no).starts_with("it is a whole number, and not"));
  ZEN_CHECK_SAME(said(Kept(3), "99999999999999999999"), "99999999999999999999 is larger than any whole number that there is here");
  ZEN_CHECK_SAME(said(Kept(0.5), "7"), "is 7");
  ZEN_CHECK_SAME(said(Kept(0.5), "1e3"), "is 1000");
  for (const char* no : {"", "inf", "nan", "1e999", "1,5", "x"}) ZEN_CHECK(said(Kept(0.5), no).starts_with("it is a number, and not"));
  ZEN_CHECK_SAME(said(Kept(true), "No"), "is " + written(Kept(false)));
  ZEN_CHECK(said(Kept(true), "0").starts_with("it is yes or no"));
  ZEN_CHECK_SAME(said(Kept("a"), "7"), "is 7");
  ZEN_CHECK(said(Kept("a"), std::string(70000, 'x')).starts_with("that is more than 64 KB"));
  const Kept sky = *garden().find("sky");
  ZEN_CHECK_SAME(said(sky, "#010203"), "is #010203");
  ZEN_CHECK_SAME(said(sky, "#01020304"), "is #01020304");
  for (const char* no : {"red", "#12345", "#12345g", "010203"}) ZEN_CHECK(said(sky, no).starts_with("it is a colour"));
  ZEN_CHECK(said(Kept(Kept::List{}), "[]").starts_with("it is a list, whose parts are changed one by one"));
}

ZEN_TEST("what its maker said of it is said before it is tried") {
  const Kept all = game({state(garden(), limits())});
  const auto of = [&](const char* path) { return limits_at(all, *where_is(all, path)); };
  ZEN_CHECK_SAME(said(Kept(3), "tulip", of("plants/0/kind")), "is 1");
  ZEN_CHECK_SAME(said(Kept(3), "2", of("plants/0/kind")), "is 2");
  ZEN_CHECK_SAME(said(Kept(3), "99", of("plants/0/kind")), "it is one of Daisy, Tulip, Sunflower, Poppy, which are 0 to 3, and not 99");
  ZEN_CHECK_SAME(said(Kept(3), "-5", of("plants/0/kind")), "it is one of Daisy, Tulip, Sunflower, Poppy, which are 0 to 3, and not -5");
  ZEN_CHECK_SAME(said(Kept(3), "Rose", of("plants/0/kind")), "it is one of Daisy, Tulip, Sunflower, Poppy, and not 'Rose'");
  ZEN_CHECK_SAME(said(Kept(3), "5", of("plants/0/grown")), "it goes from 0 to 4, and 5 is outside");
  ZEN_CHECK_SAME(said(Kept(3), "4", of("plants/0/grown")), "is 4");
  ZEN_CHECK_SAME(said(Kept("hello"), "night", of("note")), "it is one of hello, bye, and not 'night'");
  ZEN_CHECK_SAME(said(Kept(false), "yes", of("dry")), "its maker says that it is only to be read");
  ZEN_CHECK(!of("watered"));
  ZEN_CHECK_SAME(named(Kept(3), of("plants/0/kind")), "Poppy (3)");
  ZEN_CHECK_SAME(named(Kept(9), of("plants/0/kind")), "9");
  const Fields f = seen(all);
  ZEN_CHECK(at(f, "plants/0/kind")->names.size() == 4 && at(f, "plants/0/grown")->high == "4" && at(f, "dry")->fixed && !at(f, "watered")->names.size());
}

ZEN_TEST("limits that are nonsense are none") {
  const auto one = [](Kept may) { return limits_of(state(garden(), Kept(Kept::List{std::move(may)})), "watered"); };
  ZEN_CHECK(!one(Kept(7)) && !one(group({})) && !one(group({{"path", Kept("watered")}})));
  ZEN_CHECK(!one(group({{"path", Kept("watered")}, {"between", Kept(true)}, {"low", Kept(9)}, {"high", Kept(1)}})));
  ZEN_CHECK(!one(group({{"path", Kept("watered")}, {"between", Kept(true)}, {"low", Kept("a")}, {"high", Kept(1)}})));
  ZEN_CHECK(!one(group({{"path", Kept("watered/x")}, {"read", Kept(true)}})) && !one(group({{"path", Kept("")}, {"read", Kept(true)}})));
  ZEN_CHECK(!one(group({{"path", Kept("watered")}, {"one_of", Kept(Kept::List(5000, Kept("x")))}})));
  ZEN_CHECK(one(group({{"path", Kept("*")}, {"read", Kept(true)}}))->read);
  ZEN_CHECK_SAME(one(group({{"path", Kept("watered")}, {"one_of", Kept(Kept::List{Kept("a\n\x1b[31mb\xe2\x80\xae" "c")})}}))->names[0], "a  [31mbc");
}

ZEN_TEST("a name that would mislead is shown and cannot be pointed at") {
  const Kept inner = group({{"deep", Kept(1)}});
  const Fields f = seen(game({state(group({{"a/b", Kept(1)}, {"", Kept(2)}, {"twice", Kept(3)}, {"twice", Kept(4)}, {"li\nne", Kept(5)}, {"r\xe2\x80\xaewatered", Kept(6)}, {"under 0/x", Kept(7)}, {"in/to", inner}, {"good", Kept(8)}}))}));
  int fixed = 0;
  for (const msg::LiveField& each : f.all) {
    fixed += each.fixed;
    ZEN_CHECK(each.name.find('\n') == std::string::npos && each.name.find("\xe2\x80\xae") == std::string::npos && each.path.find('\n') == std::string::npos);
  }
  ZEN_CHECK_SAME(fixed, 8); // all but the first `twice` and `good`: `deep` is in one that cannot be reached
  ZEN_CHECK(!at(f, "good")->fixed && !at(f, "twice")->fixed && !at(f, "a/b"));
  // Each has a path of its own, or one could not be told from another, and those that cannot be pointed at lead nowhere: also
  // where a name is empty, and the tree has something under it.
  const Kept tricky = game({state(group({{"", group({{"1", Kept(7)}})}, {"in", group({{"", group({{"1", Kept(8)}})}, {"x", Kept(9)}, {"x", Kept(10)}})}}))});
  std::set<std::string> paths;
  for (const Kept* all : {&tricky})
    for (const msg::LiveField& each : seen(*all).all) {
      ZEN_CHECK(paths.insert(each.path).second);
      const auto where = where_is(*all, each.path);
      ZEN_CHECK_SAME(where.has_value(), !each.fixed);
    }
  ZEN_CHECK_SAME(paths.size(), 7u);
}

ZEN_TEST("words that hide something are shown clean, and are not changed here") {
  const Fields f = seen(game({state(group({{"plain", Kept("a b")}, {"hides", Kept("a\xe2\x80\x8b" "b")}, {"long", Kept(std::string(5000, 'x'))}, {"rows", Kept("a\nb")}}))}));
  ZEN_CHECK(!at(f, "plain")->fixed && at(f, "hides")->fixed && at(f, "long")->fixed && at(f, "rows")->fixed);
  ZEN_CHECK_SAME(at(f, "hides")->value, "ab");
  ZEN_CHECK(at(f, "long")->value.size() < 210);
}

ZEN_TEST("much and deep is cut, and says so") {
  const Fields many = seen(game({state(group({{"all", Kept(Kept::List(5000, Kept(1)))}, {"after", Kept(2)}}))}));
  ZEN_CHECK(many.more && many.all.size() == 52 && at(many, "after"));
  Kept::Map wide;
  for (int i = 0; i < 5000; ++i) wide.emplace_back("f" + std::to_string(i), Kept(i));
  const Fields broad = seen(game({state(Kept(std::move(wide)))}));
  ZEN_CHECK(broad.more && broad.all.size() == most_fields);
  Kept deep(1);
  for (int i = 0; i < 40; ++i) deep = group({{"in", deep}});
  const Fields down = seen(game({state(deep)}));
  ZEN_CHECK(down.more && down.all.size() == std::size_t(most_deep + 1));
}

ZEN_TEST("a tree that is none has no fields") {
  for (const Kept& all : {Kept(), Kept(7), group({}), group({{"states", Kept(1)}}), group({{"states", Kept(Kept::List{})}}), game({Kept(3)}), game({group({{"kept", Kept(3)}})}), game({group({{"is", Kept(1)}, {"kept", Kept(Kept::List{})}})})})
    ZEN_CHECK(seen(all).all.empty());
}

ZEN_TEST("a state that lies under another has its own names") {
  const Kept all = game({state(group({{"score", Kept(1)}}), {}, "Play"), state(group({{"score", Kept(2)}}), {}, "Pause")});
  const Fields f = seen(all);
  ZEN_CHECK(f.all.size() == 4 && f.all[0].name == "Pause" && f.all[0].kind == "what runs" && f.all[2].name == "Play");
  ZEN_CHECK(at(f, "score")->value == "2" && at(f, "under 0/score")->value == "1");
  ZEN_CHECK_SAME(where_is(all, "score")->whole(), "states/1/kept/score");
  ZEN_CHECK_SAME(where_is(all, "under 0/score")->whole(), "states/0/kept/score");
  for (const char* no : {"", "under 1/score", "under 9/score", "under x/score", "under 0", "under 0/", "under 0x/score", "under -1/score", "score/", "/score", "a//b", "under 0//score"}) ZEN_CHECK(!where_is(all, no));
}
