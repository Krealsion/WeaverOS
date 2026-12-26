// What nearly every application makes a compiler do, so that it is done once, beforehand, and optimised (living_box_common in
// cmake/LivingBox.cmake): Zengine's headers read, and an example of an application in the way that most are written. It is never opened.
// What is used here is not made again in an application that uses it too, so something that many use and is missing here makes each of
// them slower to build, and nothing else.
#pragma once

#include <zengine.hpp>

#include <algorithm>
#include <format>
#include <string>
#include <vector>

namespace zen_often {

inline std::string words(std::string_view form, std::format_args with) { return std::vformat(form, with); }

struct Row {
  std::string name;
  int count = 0;
  double at = 0;
  bool on = false;
  ZEN_KEEP(name, count, at, on);
};

class Example : public zen::GameState {
public:
  std::vector<Row> rows;
  std::string typed;
  int number = 0;
  ZEN_KEEP(rows, typed, number);

  static zen::Window window() { return {.title = "example", .width = 460, .height = 540}; }

  Example() {
    using namespace zen;
    root.padding(24).spacing(16);
    root.add<Text>("{} in all", [this] { return number; }).text_size(30);
    root.add<Text>("{}", [this] { return typed; });
    root.add<Text>([this] { return typed; });
    auto& list = root.add<ScrollView>().width(fill()).height(fill());
    list.add<Repeat>([this] { return int(rows.size()); }, [this](Layout& row, int i) {
      row.horizontal().spacing(10).align(Align::Center).width(fill());
      row.add<Button>("+").on_click([this, i] { ++rows[i].count; });
    }).spacing(8).width(fill());
    auto& below = root.add<Layout>().horizontal().spacing(10).width(fill());
    below.add<TextBox>(&typed).hint("A name").at_most(24).width(fill()).on_enter([this] { ++number; });
    below.add<Button>("Add").primary().enabled_when([this] { return !typed.empty(); }).on_click([this] { ++number; });
  }
};

class Game final : public ::zen::Stage<Example> {};

/// As ZEN_GAME gives one out, but under no name that a session would look for.
inline void all(void* i, ZenByteSink to, const ZenDelivery* d, const uint8_t* bytes, size_t n, const ZenHostApi* host) {
  using namespace ::loom::detail;
  do_create<Game>(to), do_destroy<Game>(i), do_describe<Game>(i, to), do_snapshot<Game>(i, to), do_policy<Game>(i, to);
  do_revive<Game>(i, bytes, n), do_handle<Game>(i, d, bytes, n, host), do_claim_published<Game>(i, bytes, n);
}

} // namespace zen_often
