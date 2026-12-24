// What living::Options makes of files, for kit/checks/options.py, which holds it against what kit/options.py makes of them.
//
//   say-options [--set <name>=<value>]... [--show <words>] <file>...

#include "options.hpp"

#include <cstdio>
#include <string>
#include <vector>

int main(int argc, char** argv) {
  std::vector<std::string> switches, files, show{""};
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--set" && i + 1 < argc) switches.push_back(argv[++i]);
    else if (a == "--show" && i + 1 < argc) show.push_back(argv[++i]);
    else files.push_back(a);
  }
  const auto say = [](const std::string& s) { std::fwrite(s.data(), 1, s.size(), stdout), std::fputc('\n', stdout); };
  for (const std::string& file : files) {
    const living::Options said = living::Options::read(std::filesystem::path(std::u8string(file.begin(), file.end())), switches);
    say("\x01== " + file);
    for (std::size_t i = 0; i < std::size(living::list::options); ++i) {
      const living::Options::Value& v = said.value(i);
      say(std::string(living::list::options[i].name) + "\t" + v.words + "\t" + std::to_string(int(v.from)) + "\t" + std::to_string(v.row));
    }
    for (const auto& each : said.troubles()) say("trouble " + said.sentence(each));
    for (const auto& each : said.hints()) say("hint " + said.sentence(each));
    for (const std::string& each : said.newer()) say("newer " + each);
    for (const std::string& each : show) say(said.shown(each));
    say(said.made_anew());
  }
  return 0;
}
