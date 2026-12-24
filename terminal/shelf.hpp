#pragma once

// What one can have: the tutorial, which came along with WeaverOS, and the applications that applications/places.json
// names, each with the repository it is installed from. A card over the terminal shows each with a sentence, and with a
// picture where there is one, after the first questions and whenever `get` is typed. To choose one is to enter the line for
// it, and nothing else: `launch` for what is in already, `take` for a .zip that is here, `get <name>` for one that is to be
// fetched. What runs is asked by the session, as about anything new.

#include <zengine.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace terminal {

struct ToHave {
  std::string name, title, is; ///< what it is called in a line, on the card, and in one sentence
  std::string picture;         ///< its file, or empty
  std::filesystem::path zip;   ///< it is here already, or
  std::string repo;            ///< it is had from there
};
/// All of it in this folder of WeaverOS's, the tutorial first.
std::vector<ToHave> what_there_is(const std::filesystem::path& source);

class Shelf : public zen::GameState {
public:
  Shelf();
  void update(double dt) override;
  void draw(zen::Graphics& g) override;

private:
  void choose(int which);
  std::vector<ToHave> _all;
  int _at = 0;
  std::string _why; ///< the one chosen last cannot be had now
  double _shown_for = 0; ///< seconds it has been in sight
  int _came_up = 0;
  bool _first = true; ///< right after the first questions
  zen::Layout* _card = nullptr;
};

} // namespace terminal
