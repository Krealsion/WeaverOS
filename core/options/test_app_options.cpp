// An application's own options.json: somebody else's file, of which nothing comes that does not fit.
#include "app_options.hpp"

#include <zengine/rehearsal.hpp>

#include <fstream>
#include <iterator>
#include <optional>
#include <random>

using namespace living;

namespace {
std::string garden() {
  std::ifstream in(GARDEN, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
std::string row(const std::string& more) { return "{\"options\": [{" + more + "}]}"; }
/// What is wrong with a file that has this one option, or "fine: its value".
std::string of(const std::string& more) {
  std::vector<std::string> wrong;
  const auto list = options_of_app("garden", row(more), &wrong);
  return !wrong.empty() ? wrong.front() : list->options.size() == 1 ? std::string("fine: ") + list->options[0].value : "nothing";
}
Options yours(const std::string& words) {
  static const auto file = std::filesystem::temp_directory_path() / ("living-app-options-" + std::to_string(std::random_device{}()) + ".txt");
  std::ofstream(file, std::ios::binary) << words;
  const Options out = Options::read(options_of_app("garden", garden(), nullptr), file);
  std::filesystem::remove(file);
  return out;
}
std::string said(const std::string& words, const char* name) {
  const Options o = yours(words);
  return o.value(name)->words + (o.troubles().empty() ? "" : " | " + o.troubles().front().words);
}
} // namespace

ZEN_TEST("the garden says what can be set of it, in the form of WeaverOS's own options") {
  std::vector<std::string> wrong;
  const auto list = options_of_app("garden", garden(), &wrong);
  ZEN_CHECK(wrong.empty());
  std::string all;
  for (const Option& o : list->options) all += std::string(o.name) + "=" + o.value + " ";
  ZEN_CHECK_SAME(all, "grows_in=20 evening=18 letters=14 hedgehog_x=446 hedgehog_y=252 grass=#6fae5a ");
  const Options o = yours("grows_in = 0.5\ngrass = #F80   # as in autumn\n");
  ZEN_CHECK_SAME(o.value("grows-in")->words + " " + o.value("grass")->words + " " + o.value("letters")->words, "0.5 #ff8800 14");
  ZEN_CHECK(o.value("nothing") == nullptr);
  ZEN_CHECK(o.shown().starts_with("What you can set in garden. Your file is "));
  ZEN_CHECK(o.shown().contains("`config garden open` opens it, and `config garden grows_in` says more of one."));
  ZEN_CHECK(o.shown("grass").contains("A colour, as #f2b84b. Counts at once.") && !o.shown("grass").contains("WEAVEROS_SET"));
  ZEN_CHECK(o.made_anew().contains("\ngrass = #ff8800\n") && o.made_anew().contains("\n#letters = 14\n") && o.made_anew().contains("# From 0.5 to 600. Counts at once.\n"));
  ZEN_CHECK_SAME(yours(o.made_anew()).value("grass")->words, "#ff8800"); // and is no remark there
}

ZEN_TEST("a number and a colour are read as a person writes them, and what does not fit is said") {
  ZEN_CHECK_SAME(said("grows_in = 2", "grows_in"), "2");
  ZEN_CHECK_SAME(said("grows_in = 2.50", "grows_in"), "2.5");
  ZEN_CHECK_SAME(said("grows_in = .75", "grows_in"), "0.75");
  ZEN_CHECK_SAME(said("grows_in = +3.", "grows_in"), "3");
  ZEN_CHECK_SAME(said("grows_in = 0.4", "grows_in"), "20 | `grows_in = 0.4`: it goes from 0.5 to 600. 20 counts meanwhile");
  ZEN_CHECK_SAME(said("grows_in = -1", "grows_in"), "20 | `grows_in = -1`: it goes from 0.5 to 600. 20 counts meanwhile");
  ZEN_CHECK_SAME(said("grows_in = 2,5", "grows_in"), "20 | `grows_in = 2,5`: it wants a number from 0.5 to 600, with a point in it and no comma. 20 counts meanwhile");
  for (const char* no : {"1e3", "nan", "inf", "0x10", "1.2.3", ".", "-", "two", "1 2", "99999999999999999"}) ZEN_CHECK(said(std::string("grows_in = ") + no, "grows_in").starts_with("20 | "));
  ZEN_CHECK_SAME(said("grass = 6FAE5B", "grass"), "#6fae5b");
  ZEN_CHECK_SAME(said("grass = #abc # so", "grass"), "#aabbcc");
  for (const char* no : {"green", "#12345", "#1234567", "#ggg", "# abc"}) ZEN_CHECK(said(std::string("grass = ") + no, "grass").starts_with("#6fae5a | "));
  ZEN_CHECK_SAME(said("leters = 20", "letters"), "14 | there is no option `leters`. `letters` perhaps?");
  ZEN_CHECK_SAME(said("frobnicate = 20", "letters"), "14 | there is no option `frobnicate`. `config garden` lists them");
}

ZEN_TEST("one row of the file is another, and all else in it is as its person has it") {
  const auto list = options_of_app("garden", garden(), nullptr);
  const auto with = [&](const std::string& text, const char* name, std::optional<std::string> value, const std::string& remark = "") { return Options::with_row(*list, text, name, value, remark); };
  // Only what is set stands in it.
  const std::string one = with(Options::begun(*list), "letters", "20", "# tried, not kept yet");
  ZEN_CHECK(one.ends_with("says what there is.\nletters = 20   # tried, not kept yet\n"));
  ZEN_CHECK_SAME(with(with("", "letters", "20"), "grass", "#ff8800"), "letters = 20\ngrass = #ff8800\n");
  ZEN_CHECK(with(one, "letters", "20").ends_with("\nletters = 20\n")); // kept: the remark goes
  ZEN_CHECK_SAME(with(one, "letters", {}), Options::begun(*list));
  ZEN_CHECK_SAME(with("letters = 20", "letters", {}), "");
  // As somebody wrote it by hand.
  const std::string mine = "# my garden\r\n\r\nLetters = 18   # for my mother\r\ngrows-in=2\r\nwhat is this\r\n";
  ZEN_CHECK_SAME(with(mine, "letters", "20"), "# my garden\r\n\r\nletters = 20   # for my mother\r\ngrows-in=2\r\nwhat is this\r\n");
  ZEN_CHECK_SAME(with(mine, "grows_in", {}), "# my garden\r\n\r\nLetters = 18   # for my mother\r\nwhat is this\r\n");
  ZEN_CHECK_SAME(with(mine, "evening", "16"), mine + "evening = 16\r\n");
  ZEN_CHECK_SAME(with(mine, "evening", {}), mine);
  ZEN_CHECK_SAME(with("letters = 18\nletters = 19\n", "letters", "20"), "letters = 20\n"); // the later one counted
  ZEN_CHECK_SAME(with("grass = #abc # so\n", "grass", "#ff8800"), "grass = #ff8800   # so\n");
  // And where all of them are shown each stays in its place.
  const std::string all = Options::made(*list);
  const std::string two = with(all, "letters", "20");
  ZEN_CHECK(two.contains("\nletters = 20\n") && !two.contains("#letters") && two.size() + 1 == all.size() + (std::string("20").size() - std::string("14").size()));
  ZEN_CHECK_SAME(with(two, "letters", {}), all);
  // What stands there is what is read.
  for (const Option& o : list->options)
    for (const std::string& text : {mine, all, std::string(), one}) {
      const std::string to = std::string(o.kind) == "colour" ? "#010203" : o.least < 1 ? "24" : "200" == std::string(o.value) ? "20" : std::to_string(int(o.least) + 1);
      const Options now = yours(with(text, o.name, to));
      if (now.value(o.name)->words != to || now.value(o.name)->from != Options::From::File) return ZEN_CHECK_SAME(std::string(o.name) + " " + now.value(o.name)->words, to);
      if (yours(with(with(text, o.name, to), o.name, {})).value(o.name)->from != Options::From::Itself) return ZEN_CHECK(!"it is still set");
    }
}

ZEN_TEST("a name may be two words, as somebody calls it") {
  std::vector<std::string> wrong;
  const auto list = options_of_app("cups", R"({"options": [{"name": "a lot", "kind": "whole", "value": 4, "least": 1, "most": 9, "says": "From when on it is a lot."},
      {"name": " a", "kind": "yes-no", "value": "no"}, {"name": "a  b", "kind": "yes-no", "value": "no"}, {"name": "a ", "kind": "yes-no", "value": "no"}, {"name": "A lot", "kind": "yes-no", "value": "no"}]})", &wrong);
  ZEN_CHECK(list->options.size() == 1 && wrong.size() == 4);
  const std::string text = Options::with_row(*list, Options::begun(*list), "a lot", "7", "# tried, not kept yet");
  ZEN_CHECK(text.ends_with("\na lot = 7   # tried, not kept yet\n"));
  ZEN_CHECK_SAME(Options::with_row(*list, "A Lot = 5   # mine\n", "a lot", "7"), "a lot = 7   # mine\n");
  const auto file = std::filesystem::temp_directory_path() / ("living-app-options-cups-" + std::to_string(std::random_device{}()) + ".txt");
  std::ofstream(file, std::ios::binary) << text;
  const Options now = Options::read(list, file); // read as any other
  std::filesystem::remove(file);
  ZEN_CHECK(now.troubles().empty() && now.value("a lot")->words == "7" && now.knows("A lot"));
  ZEN_CHECK(Options::read_given(now.given("many", {})).rows == (std::vector<std::pair<std::string, std::string>>{{"a lot", "7"}}));
}

ZEN_TEST("what is theirs is handed on as a file, whole or in part, and is read again as what it was") {
  const Options mine = yours("letters = 20\ngrass = #abc\nevening = 18\n");
  const std::string all = mine.given("spring", {}), one = mine.given("spring", {"grass"});
  ZEN_CHECK(all.starts_with("# garden, as somebody set it: spring.\n"));
  ZEN_CHECK(all.ends_with("\n[garden]\nletters = 20\ngrass = #aabbcc\n")); // and not what is as it was meant
  ZEN_CHECK(one.ends_with("\n[garden]\ngrass = #aabbcc\n"));
  using Rows = std::vector<std::pair<std::string, std::string>>;
  ZEN_CHECK(Options::read_given(all).of == "garden" && Options::read_given(all).rows == (Rows{{"letters", "20"}, {"grass", "#aabbcc"}}));
  ZEN_CHECK(Options::read_given("\xef\xbb\xbf\r\n [ garden ] \r\nLetters = 9   # mine\r\nwhat\r\n").rows == (Rows{{"letters", "9"}}));
  for (const char* other : {"", "letters = 20\n", "\x7f" "ELF\x01", "{\"garden\": 1}", "[]\nletters = 20\n", "# [garden]\n"}) ZEN_CHECK(Options::read_given(other).of.empty());
}

ZEN_TEST("a row that means nothing any more is set aside with why, and is not lost") {
  const Options o = yours("# mine\nspeed = 4\nletters = blue\ngrass = #abc\n");
  ZEN_CHECK(o.strange() == (std::vector<int>{2, 3}) && !o.shows_all());
  const std::string now = Options::set_aside("# mine\nspeed = 4\nletters = blue\ngrass = #abc\n", {{2, "there is none any more"}, {3, "it is of another kind now"}});
  ZEN_CHECK_SAME(now, "# mine\n# set aside, there is none any more: speed = 4\n# set aside, it is of another kind now: letters = blue\ngrass = #abc\n");
  ZEN_CHECK(yours(now).troubles().empty() && yours(now).hints().empty() && !yours(now).shows_all());
  ZEN_CHECK(yours(o.made_anew()).shows_all());
  ZEN_CHECK(yours("letters = 20\n").newer().empty() && !yours("letters = 20\n").shown("").contains("renew")); // it has what was set alone, and lacks nothing
  ZEN_CHECK(yours("letters = 20\n#evening = 18\n").newer() == (std::vector<std::string>{"grows_in", "hedgehog_x", "hedgehog_y", "grass"}));
  // The version before comes back, which has them: they count again, where nobody set another meanwhile.
  const auto list = options_of_app("garden", garden(), nullptr);
  std::vector<std::string> again;
  const std::string were = "# set aside, there is none any more: letters = 20   # tried, not kept yet\n# set aside, it does not fit any more: evening = 99\ngrass = #abc\n# set aside, there is none any more: grass = #fff\n";
  ZEN_CHECK_SAME(Options::taken_back_in(*list, were, &again), "letters = 20\n# set aside, it does not fit any more: evening = 99\ngrass = #abc\n# set aside, there is none any more: grass = #fff\n");
  ZEN_CHECK(again == std::vector<std::string>{"letters"});
  ZEN_CHECK_SAME(Options::taken_back_in(*list, "evening = 17\n# set aside, there is none any more: hedgehog_y = 200\n# set aside, there is none any more: grows_in = 2.5\n", &again), "evening = 17\nhedgehog_y = 200\ngrows_in = 2.5\n");
}

ZEN_TEST("its options.json is somebody else's: what does not fit is left out, and said") {
  ZEN_CHECK_SAME(of(R"("name": "speed", "kind": "number", "value": 4, "least": 0, "most": 9.5)"), "fine: 4");
  ZEN_CHECK_SAME(of(R"("name": "loud", "kind": "yes-no", "value": true)"), "fine: yes");
  ZEN_CHECK_SAME(of(R"("name": "sky", "kind": "choice", "value": "Clear", "one_of": ["clear", "cloudy"])"), "fine: clear");
  ZEN_CHECK_SAME(of(R"("name": "Speed", "kind": "words", "value": "")"), "the option `Speed` is left out: a name is a small letter, and then small letters, digits and _, with a blank between two words");
  ZEN_CHECK_SAME(of(R"("name": "../x", "kind": "words", "value": "")"), "the option `../x` is left out: a name is a small letter, and then small letters, digits and _, with a blank between two words");
  ZEN_CHECK_SAME(of(R"("name": "home", "kind": "folder", "value": "")"), "the option `home` is left out: its kind is none of yes-no, whole, number, choice, words and colour");
  ZEN_CHECK_SAME(of(R"("name": "speed", "kind": "whole", "value": "4")"), "the option `speed` is left out: it wants `least` and `most`, which say from where to where it goes");
  ZEN_CHECK_SAME(of(R"("name": "speed", "kind": "whole", "value": "4", "least": 9, "most": 1)"), "the option `speed` is left out: it wants `least` and `most`, which say from where to where it goes");
  ZEN_CHECK_SAME(of(R"("name": "speed", "kind": "whole", "value": "40", "least": 0, "most": 9)"), "the option `speed` is left out: its own value does not fit: it goes from 0 to 9");
  ZEN_CHECK_SAME(of(R"("name": "sky", "kind": "choice", "value": "clear")"), "the option `sky` is left out: it wants `one_of`, the words that one can choose from");
  ZEN_CHECK_SAME(of(R"("name": "says", "kind": "words")"), "the option `says` is left out: it wants `value`, what it is by itself");
  ZEN_CHECK(of("\"name\": \"says\", \"kind\": \"words\", \"value\": \"a\\u001b[2Jb\"").contains("is left out"));
  std::vector<std::string> wrong;
  const auto twice = options_of_app("x", R"({"options": [{"name": "a", "kind": "words", "value": "1"}, {"name": "a", "kind": "words", "value": "2"}, 7, {"name": "b", "kind": "words", "value": "3", "says": "One\u202e two\nthree.", "group": "none"}]})", &wrong);
  ZEN_CHECK(wrong.size() == 2 && twice->options.size() == 2);
  ZEN_CHECK_SAME(std::string(twice->options[1].says), "One  two three.");
  ZEN_CHECK_SAME(std::string(twice->groups.at(0).title), "How it is meant to be");
}

ZEN_TEST("whatever bytes lie there, there is a list, and all that is in it fits") {
  const std::string whole = garden();
  for (const std::string& no : {std::string(), std::string("[]"), std::string("{}"), std::string("null"), std::string("{\"options\": {}}"), std::string("\xff\xfe\x00", 3), std::string(300 * 1024, ' ')}) {
    std::vector<std::string> wrong;
    ZEN_CHECK(options_of_app("x", no, &wrong)->options.empty() && wrong.size() == 1);
  }
  std::mt19937 rng(7);
  for (int i = 0; i < 3000; ++i) {
    std::string bent = whole;
    for (int k = 0; k < 1 + int(rng() % 4); ++k) {
      const std::size_t at = rng() % bent.size();
      if (rng() % 3) bent[at] = char(rng());
      else bent.erase(at, rng() % 40);
    }
    const auto list = options_of_app("x", bent, nullptr);
    for (const Option& o : list->options)
      if (!misfit(o, o.value, nullptr).empty() || list->place_of(o.name) >= list->options.size()) return ZEN_CHECK(!"one that does not fit came out");
  }
  std::string many = "{\"options\": [";
  for (int i = 0; i < 300; ++i) many += (i ? "," : "") + std::string("{\"name\": \"a") + std::to_string(i) + "\", \"kind\": \"words\", \"value\": \"\"}";
  ZEN_CHECK_SAME(options_of_app("x", many + "]}", nullptr)->options.size(), most_app_options);
}
