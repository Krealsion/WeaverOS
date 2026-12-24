#pragma once

// A program in a window of its own: `weaveros.exe --run <command>`, which `open` starts. It is another
// process, so what goes wrong with one takes no other down, and it is there when the terminal is not.

#include "look.hpp"
#include "pane.hpp"
#include "program.hpp"
#include "window.hpp"

#include <options.hpp>
#include <zengine.hpp>

#include <memory>
#include <string>

namespace terminal {

/// What a command starts: one of WeaverOS's own programs by its word (`logs`, `push`), or what Windows finds.
Found program_of(const std::string& command);

class ProgramWindow : public zen::GameState {
public:
  static inline std::string command; ///< what to run, as it was typed; set before the window is made
  static zen::Window window();
  ProgramWindow();
  void update(double dt) override;
  void draw(zen::Graphics& g) override;

private:
  zen::Rectangle area() const;
  void write_told();
  std::unique_ptr<Pane> _pane;
  std::unique_ptr<Panel> _tried; ///< for a check alone: it hears the check's keys
  std::string _wrong, _told;
  double _size = 16, _larger = 1;
};

} // namespace terminal

loom::WeaveId mount_program_window(loom::Switchboard& bus);
