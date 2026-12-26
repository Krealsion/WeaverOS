#pragma once

// What there is to begin with: the tutorial, which came along with WeaverOS, and the applications that can be had
// (core/places). A card over the terminal shows each with a sentence, and with a picture where there is one, after the first
// questions and whenever `begin` is typed. To choose one is to enter the line for it, and nothing else: `launch` for what is
// in already, `take` for a .zip that is here, `get <name>` for one that is to be fetched. Nobody asks the network before
// that, and what runs is asked by the session, as about anything new. When it opens, card and terminal make room; when it
// does not, the card says why, and there is something else to choose.

#include <zengine.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace terminal {

struct ToHave {
  std::string name, title, is; ///< what it is called in a line, on the card, and in one sentence
  std::string picture;         ///< its file, or empty
  std::filesystem::path zip;   ///< it is here already, or
  std::string from;            ///< it is had from there: "github.com/krealsion/realm"
};
/// All of it, the tour first and then the tutorial. `source`: WeaverOS's own folder.
std::vector<ToHave> what_there_is(const std::filesystem::path& source);

class Shelf : public zen::GameState {
public:
  Shelf();
  void update(double dt) override;
  void draw(zen::Graphics& g) override;

private:
  void choose(int which);
  void lay_out(double k); ///< `k`: how much larger than usual
  std::vector<ToHave> _all;
  int _at = 0;
  double _k = 1;
  bool _waits = false; ///< for the one that was chosen
  std::string _why;    ///< it did not open
  std::chrono::steady_clock::time_point _stepped{};
  bool _plain = false; ///< without pictures, as the window is too low for them
  double _shown_for = 0; ///< seconds it has been in sight
  int _came_up = 0;
  bool _first = true; ///< right after the first questions
  zen::Layout* _card = nullptr;
};

} // namespace terminal
