// check-text: an application that is a text, for kit/checks/texts.py. It plays `application.txt` out of its files: the first row is what
// it is called, `step 3` is how much a press of Space adds, `counts apples` by which name it keeps what it counted (another name is another number, and begins at none), `falls` has it fall as it is given the text, `falls laid out` when
// its words are looked up for the window, and `falls later` a moment after. A last row without an end gets one. Where the text was made out of
// is what came with it. It keeps the text that it plays as `the text`, which is what makes it such an application.

#include <zengine.hpp>

#include <cstdlib>
#include <sstream>
#include <string>
#include <utility>
using namespace zen;

class Played : public GameState {
public:
  static Window window() { return {.title = "a text", .width = 320, .height = 180}; }

  Played() {
    root.add<Text>([this] { return _looks_beside ? std::abort(), "" : "Called: " + called; }).pin(Spot::Middle, {0, -40});
    root.add<Text>("Count: {}", &count).pin(Spot::Middle, {0, 0});
    root.add<Text>("Step: {}", &step).pin(Spot::Middle, {0, 40});
    _files = &root.add<Files>();
  }
  void update(double dt) override {
    if (const auto now = _files->read("application.txt"); now && *now != came) came = *now, take(*now);
    if (_falls && (_late += dt) > 0.4) std::abort();
    if (input.pressed(Key::Space)) count += step;
  }
  void zen_keep(Keeper& k) {
    std::string now = text;
    k("the text", now), k("the text it came with", came);
    if (!k.is_saving() && now != text) take(now); // first: by which name it counts stands in it
    k(by.c_str(), count);
    if (Kept from(Kept::Map{}); !came.empty()) from["made out of"] = "out of: " + came, k("where it is from", from);
  }

  std::string called = "nothing yet", by = "count", text, came;
  int count = 0, step = 1;

private:
  struct Files : Component {
    std::optional<std::string> read(const std::string& name) const { return ui() && ui()->assets() ? ui()->assets()->read(name) : std::nullopt; }
  };
  void take(const std::string& now) {
    const std::string was = std::exchange(by, "count");
    text = now.ends_with('\n') ? now : now + "\n", step = 1, _falls = _looks_beside = false;
    std::istringstream rows(now);
    std::getline(rows, called);
    for (std::string row; std::getline(rows, row);) {
      if (row == "falls") std::abort();
      if (row == "falls laid out") _looks_beside = true;
      if (row == "falls later") _falls = true;
      if (row.starts_with("counts ")) by = row.substr(7);
      if (row.starts_with("step ")) step = std::atoi(row.c_str() + 5);
    }
    if (by != was) count = 0;
  }
  Files* _files = nullptr;
  bool _falls = false, _looks_beside = false;
  double _late = 0;
};

ZEN_GAME(Played)
