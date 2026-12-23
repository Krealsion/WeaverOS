// weaveros.exe. One for each data folder: started again, it shows the one that is up and ends.

#include "terminal.hpp"

#include <main.hpp>

#include <cstdio>
#include <string>

loom::WeaveId zen_mount_game(loom::Switchboard& bus);

int main(int argc, char** argv) {
  bool alone = true;
  for (int i = 1; i < argc; ++i) {
    // A program in a window of its own (`open`) is a window apart, however many there are.
    if (std::string(argv[i]) == "--run") {
      std::fprintf(stderr, "weaveros: --run is not there yet\n");
      return 1;
    }
    if (std::string(argv[i]) == "--headless" || std::string(argv[i]) == "--picture") alone = false;
  }
  terminal::Place::unseen = !alone;
  if (alone && terminal::show_the_other(terminal::Place::here().data)) return 0;
  return zen::player_main(argc, argv, {"weaveros", &zen_mount_game, ""});
}
