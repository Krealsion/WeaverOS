// What an address may be, what a list and a release may say, and what is made of it when they say something else. How a place
// is asked is tried with a server that stands for GitHub, by kit/checks/places.py.

#include "places.hpp"

#include <zengine/rehearsal.hpp>

#include <string>

using namespace living::places;

namespace {
std::string repo(const std::string& address) {
  std::string why;
  const std::string is = repo_of(address, &why);
  return is.empty() ? "no: " + why : is;
}
std::string release(const std::string& name, const std::string& value) {
  std::vector<std::pair<std::string, std::string>> rows{{"form", "1"}, {"name", "\"realm\""}, {"title", "\"The Realm\""}, {"version", "\"1.2.0\""}, {"kind", "\"boxed\""}, {"weaveros", "\"0.1.0\""},
                                                        {"file", "\"realm.zip\""}, {"bytes", "567111"}, {"sha256", "\"" + std::string(64, 'a') + "\""}};
  std::string out;
  for (auto& [n, v] : rows)
    if (const std::string& is = n == name ? value : v; !is.empty()) out += (out.empty() ? "{\"" : ", \"") + n + "\": " + is;
  std::string why;
  const auto r = release_of(out + "}", &why);
  return r ? r->name + " " + r->version : why;
}
} // namespace

ZEN_TEST("a place is a repository on GitHub, however its address was copied, and nothing else is one") {
  for (const char* address : {"https://github.com/Krealsion/realm", "https://github.com/Krealsion/realm/", "https://github.com/Krealsion/realm.git", "github.com/Krealsion/realm", "https://GitHub.com/Krealsion/realm/releases/tag/v1.2",
                              "https://www.github.com/Krealsion/realm?tab=readme#top", "https://github.com:443/Krealsion/realm"})
    ZEN_CHECK_SAME(repo(address), "Krealsion/realm");
  for (const char* address : {"https://github.com", "https://github.com/Krealsion", "https://github.com/Krealsion/..", "https://github.com//realm", "https://github.com/Kre alsion/realm", "https://github.com/Krealsion/%2e%2e", ""})
    ZEN_CHECK(repo(address).starts_with("no: "));
  // What only looks like it: somewhere else behind an @, a host that begins the same, and letters that are drawn the same.
  for (const char* address : {"https://github.com@example.org/Krealsion/realm", "https://github.com.example.org/Krealsion/realm", "https://g\xd1\x96thub.com/Krealsion/realm", "https://github.com/Kr\xd0\xb5" "alsion/realm",
                              "http://github.com/Krealsion/realm", "https://github.com:8443/Krealsion/realm", "file:///C:/Krealsion/realm", "https://example.org/Krealsion/realm", "\\\\github.com\\Krealsion\\realm"})
    ZEN_CHECK(repo(address).starts_with("no: "));
  ZEN_CHECK(repo("https://example.org/a/b").find("example.org is no place that WeaverOS knows how to ask") != std::string::npos);
  ZEN_CHECK_SAME(shown("KreaIsion/Realm"), std::string("github.com/kreaision/realm")); // a large I for an l is seen so
  ZEN_CHECK(same_repo("Krealsion/Realm", "krealsion/realm") && !same_repo("Krealsion/realm", "KreaIsion/realm"));
}

ZEN_TEST("a list gives what is right in it, and says what is not") {
  const List all = read(R"({"form": 1, "all": [
    {"name": "realm", "title": "The Realm", "is": "Build\u202e a realm.\nOr two.", "kind": "boxed", "repo": "https://github.com/Krealsion/realm"},
    {"name": "Realm", "repo": "https://github.com/somebody/realm"},
    {"name": "field", "repo": "https://example.org/Krealsion/field"},
    {"name": "all", "repo": "https://github.com/Krealsion/all"},
    {"name": "../x", "repo": "https://github.com/Krealsion/x"},
    {"name": "plain", "kind": "strange", "repo": "https://github.com/ada/plain"}]})", false);
  ZEN_CHECK(all.all.size() == 2 && all.troubles.size() == 4);
  ZEN_CHECK_SAME(all.all[0].is, std::string("Build a realm. Or two."));
  ZEN_CHECK(read(R"({"form": 1, "all": [{"name": "realm", "repo": "https://github.com/Krealsion/realm", "account": 7}]})", false).all.at(0).account == 7 && all.all[0].account == 0);
  ZEN_CHECK(read(R"({"form": 1, "all": [{"name": "realm", "repo": "https://github.com/Krealsion/realm", "account": 7}]})", true).all.at(0).account == 0); // a list of one's own says nothing of that
  ZEN_CHECK(all.named("REALM") && all.named("realm")->repo == "Krealsion/realm" && !all.named("field"));
  ZEN_CHECK(all.all[1].title == "plain" && all.all[1].kind.empty());
  ZEN_CHECK(all.troubles[0].find("that name is in it twice") != std::string::npos && all.troubles[1].find("example.org") != std::string::npos);
  const List again = read(text_of(all.all), true);
  ZEN_CHECK(again.all.size() == 2 && again.troubles.empty() && again.all[1].own && again.all[0].is == all.all[0].is);
  for (const char* text : {"", "{", "[]", "{\"form\": 1}", "{\"all\": []}", "{\"form\": \"1\", \"all\": []}"}) ZEN_CHECK(read(text, false).all.empty() && read(text, false).troubles.size() == 1);
  ZEN_CHECK_SAME(read("{\"form\": 2, \"all\": []}", false).troubles.at(0), std::string("it was written for a newer WeaverOS than this"));
}

ZEN_TEST("the list that comes with WeaverOS is whole, and says of each what it is") {
  const List all = read(came_with(), false);
  ZEN_CHECK(!all.all.empty() && all.troubles.empty());
  for (const Place& p : all.all) ZEN_CHECK(p.title != p.name && !p.is.empty() && p.is.size() <= 90 && p.kind == "boxed" && p.account == weaveros_account);
}

ZEN_TEST("a place that is not public yet says so, and is had by its name all the same") {
  const List all = read("{\"form\": 1, \"all\": [{\"name\": \"realm\", \"repo\": \"https://github.com/Krealsion/realm\", \"soon\": true}, {\"name\": \"field\", \"repo\": \"https://github.com/Krealsion/field\", \"soon\": false}]}", false);
  ZEN_CHECK(all.named("realm") && all.named("realm")->soon && all.named("field") && !all.named("field")->soon);
}

ZEN_TEST("a name that could be read as another's is told, and one that is only near it is not") {
  for (const char* like : {"rea1m", "Reaim", "the-realm", "re-alm", "reallm", "realrn"}) ZEN_CHECK(alike(like, "realm"));
  for (const char* other : {"realm", "Realm", "real", "realms", "dream", "field"}) ZEN_CHECK(!alike(other, "realm"));
  ZEN_CHECK(alike("wind0vvs", "windows"));
}

ZEN_TEST("WeaverOS's own release is found by its kind, with its version and its sum, or not at all") {
  const std::string a(64, 'a'), b(64, 'B'), setup = "windows-x64-setup.exe", builder = "windows-x64-builder-setup.exe";
  const std::string sums = a + "  weaveros-0.1.1-windows-x64-builder-setup.exe\n" + b + " *weaveros-0.1.1-windows-x64-setup.exe\r\n" + a + "  weaveros-0.1.1-windows-x64.zip\n" + a + "  RELEASE-NOTES.md\n";
  const auto is = [](const std::string& sums, const std::string& ends) {
    std::string why;
    const auto r = weaveros_in(sums, ends, &why);
    return r ? r->version + " " + r->sha256.substr(0, 2) + " " + r->file : "no: " + why.substr(0, 20);
  };
  ZEN_CHECK_SAME(is(sums, setup), std::string("0.1.1 bb weaveros-0.1.1-windows-x64-setup.exe"));
  ZEN_CHECK(later("0.1.10", "0.1.9") && later("0.2", "0.1.9") && !later("0.1.1", "0.1.1") && !later("0.1.1", "0.1.2"));
  ZEN_CHECK_SAME(is(sums, builder), std::string("0.1.1 aa weaveros-0.1.1-windows-x64-builder-setup.exe"));
  for (const std::string& none : {std::string{}, std::string("weaveros-0.1.1-windows-x64-setup.exe"), a.substr(1) + "  weaveros-0.1.1-windows-x64-setup.exe", std::string(64, 'x') + "  weaveros-0.1.1-windows-x64-setup.exe",
                                  a + "  weaveros-../../x-windows-x64-setup.exe", a + "  weaveros--windows-x64-setup.exe", a + "  other-0.1.1-windows-x64-setup.exe", a + "  weaveros-0.1.1-windows-x64-setup.exe.txt", a + "  weaveros-0.1.1-evil-windows-x64-setup.exe",
                                  sums + a + "  weaveros-0.1.2-windows-x64-setup.exe\n"})
    ZEN_CHECK(is(none, setup).starts_with("no: "));
}

ZEN_TEST("a release says what there is, or nothing is taken from it") {
  ZEN_CHECK_SAME(release("", ""), std::string("realm 1.2.0"));
  ZEN_CHECK_SAME(release("form", "2"), std::string("it was put together for a newer WeaverOS than this one"));
  for (const auto& [name, value] : {std::pair{"form", ""}, {"form", "\"1\""}, {"name", ""}, {"name", "\"root\""}, {"name", "\"a b\""}, {"version", ""}, {"version", "\"1.2, allowed\""}, {"kind", "\"harmless\""}, {"file", "\"../realm.zip\""},
                                    {"file", "\"realm.exe\""}, {"file", "\"a/b.zip\""}, {"bytes", ""}, {"bytes", "-1"}, {"bytes", "99999999999"}, {"sha256", ""}, {"sha256", "\"aaaa\""}})
    ZEN_CHECK(release(name, value) != "realm 1.2.0" && !release(name, value).empty());
}

ZEN_TEST("whose a repository is comes out of an answer about that one alone, and only with both numbers") {
  const auto says = [](const char* text) {
    const auto w = whose_in(text, "Ada/garden");
    return w ? std::to_string(w->account) + " " + std::to_string(w->repository) : std::string("nothing");
  };
  ZEN_CHECK_SAME(says(R"({"id": 7, "full_name": "ada/Garden", "private": false, "description": null, "score": 1.5, "owner": {"login": "ada", "id": 1001, "type": "User"}})"), "1001 7");
  for (const char* text : {"", "[]", "<html>Sign in</html>", R"({"message": "Not Found"})", R"({"id": 7, "full_name": "ada/other", "owner": {"id": 1001}})", R"({"id": 7, "owner": {"id": 1001}})",
                           R"({"id": 7, "full_name": "ada/garden"})", R"({"id": 7, "full_name": "ada/garden", "owner": 1001})", R"({"id": 7, "full_name": "ada/garden", "owner": {"id": "1001"}})",
                           R"({"id": 7, "full_name": "ada/garden", "owner": {"id": 0}})", R"({"id": 7, "full_name": "ada/garden", "owner": {"id": -5}})", R"({"full_name": "ada/garden", "owner": {"id": 1001}})"})
    ZEN_CHECK_SAME(std::string(text) + " -> " + says(text), std::string(text) + " -> nothing");
}
