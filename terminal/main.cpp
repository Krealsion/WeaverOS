// weaveros. One for each data folder: started again, it shows the one that is up and ends. `--show` is what the hotkey does,
// so it also puts away one that is in front: for the desktop's own settings to call, where no program has a key for itself.

#include "chore.hpp"
#include "program_window.hpp"
#include "room.hpp"
#include "terminal.hpp"
#include "window.hpp"

#include <main.hpp>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

loom::WeaveId zen_mount_game(loom::Switchboard& bus);

int main(int argc, char** argv) {
  if (argc > 1 && std::string(argv[1]) == "--chore") return terminal::chore({argv + 2, argv + argc}); // with no window (chore.hpp)
  bool alone = true, as_hotkey = false;
  for (int i = 1; i < argc; ++i) {
    // A program in a window of its own (`open`) is a window apart, however many there are.
    if (std::string(argv[i]) == "--run") {
      terminal::ProgramWindow::command = terminal::after_run();
      terminal::take_all_keys(false);
      argc = i; // what comes after is the program's
      argv[argc] = nullptr;
      return zen::player_main(argc, argv, {"weaveros-program", &mount_program_window, ""});
    }
    if (std::string(argv[i]) == "--again" && i + 1 < argc) { // in another one's place (again.hpp)
      terminal::Place::again = std::strtoul(argv[i + 1], nullptr, 10);
      for (int k = i; k + 2 <= argc; ++k) argv[k] = argv[k + 2]; // the last of them is the null at the end
      argc -= 2, --i;
      continue;
    }
    if (std::string(argv[i]) == "--set" && i + 1 < argc) { // an option for this once, before the person's config.txt
      terminal::Place::set.push_back(argv[i + 1]);
      for (int k = i; k + 2 <= argc; ++k) argv[k] = argv[k + 2];
      argc -= 2, --i;
      continue;
    }
    if (std::string(argv[i]) == "--show") {
      for (int k = i; k + 1 <= argc; ++k) argv[k] = argv[k + 1];
      as_hotkey = true, --argc, --i;
      continue;
    }
    if (std::string(argv[i]) == "--out-of-sight") {
      for (int k = i; k + 1 <= argc; ++k) argv[k] = argv[k + 1];
      terminal::Place::out_of_sight = true, --argc, --i;
      continue;
    }
    if (std::string(argv[i]) == "--headless" || std::string(argv[i]) == "--picture") alone = false;
  }
  terminal::Place::unseen = !alone;
  if (alone && terminal::Place::out_of_sight && !terminal::the_other(terminal::Place::here().data).empty()) return 0;
  if (alone && !terminal::Place::again && terminal::show_the_other(terminal::Place::here().data, as_hotkey)) return 0;
  if (alone) terminal::delete_those_before();
  if (alone) std::thread([] { (void)terminal::sweep_rooms(terminal::Place::here().data); }).detach(); // of a maker that is gone
  terminal::take_all_keys(true);
  return zen::player_main(argc, argv, {"weaveros", &zen_mount_game, ""});
}
