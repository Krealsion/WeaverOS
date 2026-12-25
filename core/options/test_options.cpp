#include "options.hpp"

#include <zengine/rehearsal.hpp>

#include <cstdlib>
#include <fstream>
#include <random>

using living::Options;

namespace {
std::filesystem::path folder() {
  static const std::filesystem::path at = [] {
    const auto f = std::filesystem::temp_directory_path() / ("living-options-" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(f);
    return f;
  }();
  return at;
}
Options of(const std::string& words, const std::vector<std::string>& switches = {}) {
  std::ofstream(folder() / "config.txt", std::ios::binary) << words;
  return Options::read(folder() / "config.txt", switches);
}
std::string first(const Options& o) { return o.troubles().empty() ? "" : o.sentence(o.troubles().front()); }
} // namespace

ZEN_TEST("a file that is not there sets nothing, and nothing is wrong with that") {
  const Options o = Options::read(folder() / "none.txt");
  ZEN_CHECK_SAME(o.whole("letters"), 16);
  ZEN_CHECK_SAME(o.words("colors"), "dark");
  ZEN_CHECK(!o.there() && o.troubles().empty() && o.newer().empty());
}

ZEN_TEST("the file as it is made sets nothing, and nothing in it is wrong or strange") {
  const Options o = of(Options::made());
  ZEN_CHECK(o.there() && o.troubles().empty() && o.hints().empty() && o.newer().empty());
  for (std::size_t i = 0; i < std::size(living::list::options); ++i) ZEN_CHECK(o.value(i).from == Options::From::Itself);
}

ZEN_TEST("every value that an option has by itself may be written into the file") {
  std::map<std::string, std::string> all;
  for (const living::Option& o : living::list::options) all[o.name] = o.value;
  const Options o = of(Options::made(all));
  ZEN_CHECK_SAME(first(o), "");
  for (std::size_t i = 0; i < std::size(living::list::options); ++i) ZEN_CHECK(o.value(i).from == Options::From::File && o.value(i).words == living::list::options[i].value);
}

ZEN_TEST("a value is taken however a person may write it") {
  const Options o = of("\xef\xbb\xbf[look]\r\n  Letters=18   # larger\r\ncolors = \"Light\"\r\nstays-above = Off\r\nhotkey = alt + ctrl + t\r\nSOUND = on");
  ZEN_CHECK_SAME(first(o), "");
  ZEN_CHECK_SAME(o.whole("letters"), 18);
  ZEN_CHECK_SAME(o.words("colors"), "light");
  ZEN_CHECK_SAME(o.words("hotkey"), "Ctrl+Alt+T");
  ZEN_CHECK(o.yes("sound") && !o.yes("stays_above"));
}

ZEN_TEST("what is wrong is said with its row, what was perhaps meant and what counts meanwhile, and the rest counts") {
  const Options o = of("leters = 20\nletters = 200\ncolors = lihgt\nletters 20\nhello there\nsound = yes\nheight = \"50\nopens =\n");
  std::vector<std::string> said;
  for (const auto& t : o.troubles()) said.push_back(o.sentence(t));
  const std::vector<std::string> wanted{
      "config.txt, row 1: there is no option `leters`. `letters` perhaps?", "config.txt, row 2: `letters = 200`: it goes from 10 to 40. 16 counts meanwhile.",
      "config.txt, row 3: `colors = lihgt`: it is one of dark, light, contrast, ember, slate, night, dark-before. `light` perhaps? dark counts meanwhile.", "config.txt, row 4: there is no = in it: `letters = 20` perhaps? 16 counts meanwhile.",
      "config.txt, row 5: `hello there` is no option: one is written as `name = value`, and a row of words begins with a #.",
      "config.txt, row 7: `height = \"50`: the quote at its beginning has none at its end. 40 counts meanwhile.", "config.txt, row 8: `opens = `: nothing stands after the =. top counts meanwhile."};
  ZEN_CHECK_SAME(said.size(), wanted.size());
  for (std::size_t i = 0; i < std::min(said.size(), wanted.size()); ++i) ZEN_CHECK_SAME(said[i], wanted[i]);
  ZEN_CHECK(o.yes("sound"));
}

ZEN_TEST("a value behind a # is pointed out, and so is a second row for one option") {
  const Options o = of("# letters = 20\n#colors = dark\nheight = 50\nheight = 60\n");
  ZEN_CHECK(o.troubles().empty());
  ZEN_CHECK_SAME(o.hints().size(), std::size_t(2));
  ZEN_CHECK_SAME(o.sentence(o.hints()[0]), "config.txt, row 1: `letters = 20` stands behind a #, so it does nothing. Take the # away if you mean it.");
  ZEN_CHECK_SAME(o.whole("height"), 60);
}

ZEN_TEST("a switch goes before the environment, that before the file, and one that is wrong before nothing") {
#if defined(_WIN32)
  _putenv_s("WEAVEROS_SET_LETTERS", "22"), _putenv_s("WEAVEROS_SET_HEIGHT", "tall");
#else
  setenv("WEAVEROS_SET_LETTERS", "22", 1), setenv("WEAVEROS_SET_HEIGHT", "tall", 1);
#endif
  const std::string file = "letters = 20\nheight = 60\n";
  const Options a = of(file), b = of(file, {"letters=24"}), c = of(file, {"letters=many"});
  ZEN_CHECK_SAME(a.whole("letters"), 22);
  ZEN_CHECK_SAME(a.whole("height"), 60);
  ZEN_CHECK_SAME(first(a), "WEAVEROS_SET_HEIGHT in the environment: `height = tall`: it wants a whole number from 20 to 100. 60 counts meanwhile.");
  ZEN_CHECK_SAME(b.whole("letters"), 24);
  ZEN_CHECK_SAME(c.whole("letters"), 22);
  ZEN_CHECK(a.made_anew().find("\nletters = 20\n") != std::string::npos); // the file's own, whatever goes before it
#if defined(_WIN32)
  _putenv_s("WEAVEROS_SET_LETTERS", ""), _putenv_s("WEAVEROS_SET_HEIGHT", "");
#else
  unsetenv("WEAVEROS_SET_LETTERS"), unsetenv("WEAVEROS_SET_HEIGHT");
#endif
}

ZEN_TEST("made anew it has all that was set, and what was not understood behind a #") {
  const Options was = of("letters = 20\nfrobnicate = 3\n");
  ZEN_CHECK_SAME(was.newer().size(), std::size(living::list::options) - 1);
  const Options now = of(was.made_anew());
  ZEN_CHECK_SAME(first(now), "");
  ZEN_CHECK_SAME(now.whole("letters"), 20);
  ZEN_CHECK(now.newer().empty() && was.made_anew().ends_with("# frobnicate = 3\n"));
}

ZEN_TEST("a theme is one that comes with it, or a file in the folder themes, and nothing else") {
  namespace fs = std::filesystem;
  fs::create_directories(folder() / "themes" / "deep.theme");
  for (const char* name : {"Mine.theme", "dark.theme", "notes.txt", ".theme"}) std::ofstream(folder() / "themes" / name) << "accent: #fff\n";
  for (const auto& [said, is] : {std::pair{"mine", "Mine"}, {"MINE.THEME", "Mine"}, {"Ember", "ember"}, {"dark", "dark"}}) {
    const Options o = of(std::string("colors = ") + said);
    ZEN_CHECK_SAME(first(o) + o.words("colors"), is);
  }
  ZEN_CHECK_SAME(first(of("colors = mien")), "config.txt, row 1: `colors = mien`: it is one of dark, light, contrast, ember, slate, night, dark-before, Mine. `Mine` perhaps? dark counts meanwhile.");
  for (const char* no : {"deep", "notes", "../themes/Mine", "themes/Mine"}) ZEN_CHECK_SAME(of(std::string("colors = ") + no).words("colors"), "dark");
  fs::remove_all(folder() / "themes");
}

ZEN_TEST("a session has the file beside it, and one in a home elsewhere has none") {
  ZEN_CHECK(living::options_of_home(folder() / "session") == folder() / "config.txt");
  ZEN_CHECK(living::options_of_home(folder() / "tried").empty());
}
