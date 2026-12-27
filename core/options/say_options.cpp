// What living::Options makes of files, for kit/checks/options.py, which holds it against what kit/options.py makes of them.
//
//   say-options [--of <name> <options.json>] [--set <name>=<value>]... [--show <words>] <file>...

#include "app_options.hpp"
#include "options.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

int main(int argc, char** argv) {
  std::vector<std::string> switches, files, show{""}, wrong;
  std::shared_ptr<const living::OptionList> list;
  const auto path = [](const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); };
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--of" && i + 2 < argc) {
      std::ifstream in(path(argv[i + 2]), std::ios::binary);
      list = living::options_of_app(argv[i + 1], std::string(std::istreambuf_iterator<char>(in), {}), &wrong), i += 2;
    } else if (a == "--set" && i + 1 < argc) switches.push_back(argv[++i]);
    else if (a == "--show" && i + 1 < argc) show.push_back(argv[++i]);
    else files.push_back(a);
  }
  const auto say = [](const std::string& s) { std::fwrite(s.data(), 1, s.size(), stdout), std::fputc('\n', stdout); };
  for (const std::string& each : wrong) say("left out: " + each);
  for (const std::string& file : files) {
    const living::Options said = list ? living::Options::read(list, path(file)) : living::Options::read(path(file), switches);
    say("\x01== " + file);
    for (std::size_t i = 0; i < said.list().options.size(); ++i) {
      const living::Options::Value& v = said.value(i);
      say(std::string(said.list().options[i].name) + "\t" + v.words + "\t" + std::to_string(int(v.from)) + "\t" + std::to_string(v.row));
    }
    for (const auto& each : said.troubles()) say("trouble " + said.sentence(each));
    for (const auto& each : said.hints()) say("hint " + said.sentence(each));
    for (const std::string& each : said.newer()) say("newer " + each);
    for (const std::string& each : show) say(said.shown(each));
    say(said.made_anew());
  }
  return 0;
}
