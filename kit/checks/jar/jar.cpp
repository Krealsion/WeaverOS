// check-jar: a jar with stones in it, for kit/checks/aside.py. Each other file here is another build of it, in which one thing is another, as
// a maker changes it who does not think of what is kept already:
//
//     names     two of the names that it keeps by are others: `count` is `tally`, and a stone's `title` its `name`
//     carried   the same, and it takes what was kept by the old ones along
//     more      it keeps one thing more, and one no more that was empty
//     order     the moods stand in another order, so that the same number is another mood. Nobody can see that from outside
//     poems     it is another program altogether, that knows of no jar
//
// What it keeps is never twice the same, as time goes by in it.
#include <zengine.hpp>

#include <algorithm>
#include <format>
#include <string>
#include <vector>
using namespace zen;

#if defined(JAR_ORDER)
inline const char* const moods[] = {"calm", "glad", "sad"};
#else
inline const char* const moods[] = {"glad", "sad", "calm"};
#endif
constexpr int as_it_comes = 1;

struct Stone {
  std::string title;
  int mood = 0;
#if defined(JAR_CARRIED)
  void zen_keep(Keeper& k) {
    if (!k.is_saving()) k("title", title);
    k("name", title), k("mood", mood);
  }
#elif defined(JAR_NAMES)
  void zen_keep(Keeper& k) { k("name", title), k("mood", mood); }
#else
  ZEN_KEEP(title, mood);
#endif
};

class Jar : public GameState {
public:
  int count = 0;
  double open_for = 0;
  std::vector<Stone> things;
#if defined(JAR_MORE)
  std::string label = "a jar";
  ZEN_KEEP(count, things, open_for, label);
#elif defined(JAR_CARRIED)
  void zen_keep(Keeper& k) {
    if (!k.is_saving()) k("count", count);
    k("tally", count), k("things", things), k("open_for", open_for);
  }
#elif defined(JAR_NAMES)
  void zen_keep(Keeper& k) { k("tally", count), k("things", things), k("open_for", open_for); }
#else
  std::vector<int> spare; // nothing is ever in it
  ZEN_KEEP(count, things, spare, open_for);
#endif

  static Window window() { return {.title = "Jar", .width = 480, .height = 320}; }
  Jar() {
    root.padding(16).spacing(6);
    root.add<Text>([this] { return std::format("{} in the jar: {}", count, all()); });
    root.add<Button>("Put one in").on_click([this] { ++count, things.push_back({std::format("stone {}", count), as_it_comes}); });
  }
  void update(double dt) override { open_for += dt; }

private:
  std::string all() const {
    std::string out;
    for (const Stone& s : things) out += (out.empty() ? "" : ", ") + (s.title.empty() ? std::string("one without a name") : s.title) + " is " + moods[std::clamp(s.mood, 0, 2)];
    return out.empty() ? "nothing" : out;
  }
};

class Poems : public GameState {
public:
  int written = 0;
  ZEN_KEEP(written);
  static Window window() { return {.title = "Poems", .width = 480, .height = 320}; }
  Poems() {
    root.padding(16).spacing(6);
    root.add<Text>("{} poems", &written);
    root.add<Button>("Write one").on_click([this] { ++written; });
    hear<msg::Note>([](const msg::Note&) {}); // so that it does not come in place, but as another weave
  }
};

#if defined(JAR_POEMS)
ZEN_GAME(Poems, Hears<msg::Note>, Says<>)
#else
ZEN_GAME(Jar)
#endif
