// @NAME@: a window with a button that counts. Change what you like, build it again, and it changes while it is open.

#include <zengine.hpp>
using namespace zen;

/// What it says to first-steps, WeaverOS's tutorial, when that is open. Take it out, and the two lines with `hello`, once
/// you need it no more.
struct Hello {
  std::string from, words;
  std::int64_t count = 0;
  ZENGINE_SHAPE(Hello, "first.Hello", 1, ZEN_FIELDS(from, words, count));
};

class @CLASS@ : public GameState {
public:
  std::string words = "Press me";
  int count = 0;
  ZEN_KEEP(count); // what goes on through new code and a restart

  static Window window() { return {.title = "@NAME@", .width = 480, .height = 270}; }

  @CLASS@() {
    auto& page = root.add<Layout>().spacing(18).align(Align::Center).pin(Spot::Middle);
    page.add<Text>("{}", &count).text_size(64);
    page.add<Button>(&words).primary().on_click([this] { ++count, hello(); });
  }

  void update(double) override {
    if (!_said) hello();
  }

private:
  void hello() { tell("living.piece.first-steps", Hello{"@NAME@", words, count}), _said = true; }
  bool _said = false;
};

ZEN_GAME(@CLASS@, Hears<>, Says<Hello>)
