// What `update` finds, as kit/newer says it: which of it can be had first, what of it stands in one row, and that nobody's words are more
// than words in it.
#include "newer.hpp"

#include <zengine/rehearsal.hpp>

using namespace terminal;
using State = Newer::State;

ZEN_TEST("a row is read, and what is none is nothing") {
  const auto n = newer_of(R"({"place": "agent", "name": "Ada", "state": "newer", "commit": "0123456789abcdef", "at": 1766600000, "version": "0.1.1", "commits": 3, "why_not": "", "new": [["head", "Today"], ["", "One", "One of two."], ["", "Two"]]})");
  ZEN_CHECK(n && n->state == State::Newer && n->place == "agent" && n->name == "Ada" && n->commit == "0123456789abcdef" && n->at == 1766600000 && n->commits == 3 && n->version == "0.1.1");
  ZEN_CHECK(n && n->all.size() == 3 && n->all[0].head && !n->all[1].head && n->all[2].words == "Two" && n->all[1].whole == "One of two." && n->all[2].whole.empty());
  for (const char* none : {"", "Traceback (most recent call last):", "[]", "{}", R"({"place": "agent"})", R"({"place": "agent", "state": "grand"})", R"({"state": "newer"})", R"({"place": 3, "state": "newer"})"}) ZEN_CHECK(!newer_of(none));
  ZEN_CHECK(newer_of(R"({"place": "here", "commit": "01", "branch": "main"})")->state == State::Here);
}

ZEN_TEST("somebody else's words are words, and not without end") {
  std::string many;
  for (int i = 0; i < 500; ++i) many += R"(, ["", "again"])";
  const auto n = newer_of("{\"place\": \"agent\", \"state\": \"newer\", \"name\": \"A\\u001b[2Jda\", \"new\": [[\"\", \"red \\u001b[31m\\nand on\\u202e\"], 3, [1, 2], [\"\"]" + many + "]}");
  ZEN_CHECK(n && n->name.find('\x1b') == std::string::npos && n->all.size() == 60);
  ZEN_CHECK(n && n->all[0].words.find_first_of("\x1b\n") == std::string::npos && n->all[0].words.find("\xe2\x80\xae") == std::string::npos);
}

ZEN_TEST("what can be had comes first, the newest of it before all, and the way back is the last") {
  std::vector<Newer> all{{.state = State::Back, .place = "back", .at = 9}, {.state = State::Trouble, .place = "web"}, {.state = State::Newer, .place = "folder", .at = 5}, {.state = State::Newer, .place = "agent", .at = 7}};
  put_in_order(all);
  std::string order;
  for (const Newer& n : all) order += n.place + " ";
  ZEN_CHECK_SAME(order, std::string("agent folder web back "));
}

ZEN_TEST("one row has whole sentences, as many as there is room for") {
  Newer n{.state = State::Newer, .place = "agent", .words = "it"};
  ZEN_CHECK_SAME(in_short(n, 40), std::string("it"));
  n.all = {{true, "Today"}, {false, "Games lie over your places"}, {false, "Each has a button"}, {false, "A bar"}};
  ZEN_CHECK_SAME(in_short(n, 50), std::string("Games lie over your places  \xc2\xb7  Each has a button"));
  ZEN_CHECK_SAME(in_short(n, 5), std::string("Games lie over your places")); // the page cuts it, where it is too long
  n.place = "folder", n.words = "not built yet";
  ZEN_CHECK_SAME(in_short(n, 50), std::string("not built yet"));
}

ZEN_TEST("what is new is read out of the page beside it, by what stands in bold") {
  const auto said = [](const std::string& page) {
    std::string out;
    for (const Newer::Said& s : new_in(page)) out += (s.head ? "[" + s.words + "]" : s.words + "|" + s.whole) + ";";
    return out;
  };
  ZEN_CHECK_SAME(said("# What is new\n\n## This evening\n**A key,** wherever.\n- **Letters look good.**\nplain\n\n**Being built now:** x\n## Empty\n"), std::string("[This evening];A key|A key, wherever.;Letters look good|Letters look good.;"));
  ZEN_CHECK_SAME(said("# WeaverOS 0.1.1\n**Not this.** It is about all of it.\n## What is new\n- **Mends.** Three.\n### Games\n- **A river.** It flows.\n## Which file\n- **Nor this.**\n"), std::string("Mends|Mends. Three.;[Games];A river|A river. It flows.;"));
  ZEN_CHECK_SAME(said("") + said("**half") + said("**") + said("****") + said("**.**"), std::string());
}

ZEN_TEST("a place is meant by the agent's name, in whatever letters, and by GitHub's") {
  ZEN_CHECK_SAME(place_meant("vision", "Vision") + " " + place_meant(" GitHub ", "Vision") + " " + place_meant("the web", ""), std::string("agent web web"));
  ZEN_CHECK_SAME(place_meant("ada", "Vision") + place_meant("", "") + place_meant("main, pulled", "Vision"), std::string());
}
