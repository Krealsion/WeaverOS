// check-full: it keeps more and more, for kit/checks/full.py: many small things by one button, a large one by another. It says how much there is, and
// whether what it was given back is whole.
#include <zengine.hpp>
#include <format>
#include <string>
#include <vector>
using namespace zen;
struct Small {
  std::string name, note;
  int kind = 0, minutes = 0;
  double at = 0;
  bool done = false;
  ZEN_KEEP(name, note, kind, minutes, at, done);
};
class Full : public GameState {
public:
  std::vector<Small> small;
  std::vector<std::string> large;
  int count = 0;
  ZEN_KEEP(small, large, count);
  static Window window() { return {.title = "Full", .width = 460, .height = 520}; }
  Full() {
    root.padding(14).spacing(6);
    root.add<Text>([this] {
      std::size_t bytes = 0;
      for (const auto& l : large) bytes += l.size();
      return std::format("small {}, large {} with {} KB, count {}", small.size(), large.size(), bytes >> 10, count);
    });
    for (const int n : {100, 1000, 10000, 100000}) root.add<Button>(std::format("Add {}", n)).on_click([this, n] {
      for (int i = 0; i < n; ++i) small.push_back({std::format("thing {}", small.size()), "some words about it", i % 5, 30, i * 0.5, i % 2 == 0});
      ++count;
    });
    for (const int kb : {256, 1024, 8192, 65536}) root.add<Button>(std::format("Large {}", kb)).on_click([this, kb] { large.push_back(std::string(std::size_t(kb) << 10, 'x')), ++count; });
    root.add<Button>("One more").on_click([this] { ++count; });
    root.add<Button>("Take it out").on_click([this] { small.clear(), large.clear(); });
  }
};
ZEN_GAME(Full)
