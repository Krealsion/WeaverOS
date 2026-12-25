// A window's places: split, closed, gone through and written down.
#include "arrangement.hpp"

#include <zengine/rehearsal.hpp>

#include <random>
#include <set>

using namespace terminal;

namespace {
const zen::Rectangle room{0, 0, 1920, 1040};
bool sound(const Arrangement& a) {
  double all = 0;
  std::set<int> seen;
  int you = 0;
  for (const auto& p : a.boxes(room, 0)) {
    if (!seen.insert(p.place).second || p.box.width < 0 || p.box.height < 0) return false;
    all += p.box.width * p.box.height, you += a.what(p.place) == "you";
  }
  return you == 1 && seen.size() == a.count() && std::abs(all - room.width * room.height) < 1;
}
} // namespace

ZEN_TEST("one place at first, and it cannot be closed") {
  Arrangement a;
  ZEN_CHECK(sound(a) && a.count() == 1 && !a.close(a.you()) && a.beside(a.you(), Way::Left) == -1);
}

ZEN_TEST("a place is split, gone to, made wider and closed, and the room is always all in use") {
  Arrangement a;
  const int right = a.split(a.you(), false, "agents"), under = a.split(right, true, "letters");
  ZEN_CHECK(sound(a) && a.count() == 3);
  ZEN_CHECK_SAME(std::int64_t(a.beside(a.you(), Way::Right)), std::int64_t(right));
  ZEN_CHECK_SAME(std::int64_t(a.beside(right, Way::Down)), std::int64_t(under));
  ZEN_CHECK_SAME(std::int64_t(a.beside(under, Way::Left)), std::int64_t(a.you()));
  ZEN_CHECK(a.move_line(under, Way::Left, 10));
  ZEN_CHECK_SAME(a.boxes(room, 0)[0].box.width, 768.0);
  ZEN_CHECK(a.close(right) && sound(a) && a.count() == 2 && a.what(under) == "letters" && a.beside(a.you(), Way::Right) == under);
  a.put(under, "you"); // they change places
  ZEN_CHECK(sound(a) && a.what(under) == "you" && a.count() == 2);
}

ZEN_TEST("as text and back it is the same, with its options") {
  Arrangement a = Arrangement::usual();
  ZEN_CHECK(sound(a) && a.count() == 5);
  a.buttons = true;
  for (const auto& p : a.boxes(room, 0))
    if (a.what(p.place) == "letters") a.set(p.place, "show", "7"), ZEN_CHECK_SAME(std::int64_t(a.number(p.place, "show")), 7);
  std::vector<std::string> troubles;
  const Arrangement b = Arrangement::from_text(a.to_text("mine\nindeed"), "full.txt", &troubles);
  ZEN_CHECK(troubles.empty());
  ZEN_CHECK_SAME(b.to_text(), a.to_text());
}

ZEN_TEST("what is wrong in a file is said by its row, and there is a window all the same") {
  const auto troubles_of = [](const std::string& text) {
    std::vector<std::string> t;
    const Arrangement a = Arrangement::from_text(text, "full.txt", &t);
    ZEN_CHECK(sound(a));
    std::string all;
    for (const std::string& each : t) all += each + "\n";
    return all;
  };
  ZEN_CHECK_SAME(troubles_of(""), "");
  ZEN_CHECK(troubles_of("split across 30\n  weather\n  you\n").find("row 2: there is nothing called `weather`") != std::string::npos);
  ZEN_CHECK(troubles_of("split across 30\n  agents\n").find("one is missing") != std::string::npos);
  ZEN_CHECK(troubles_of("agents\n").find("no row `you`") != std::string::npos);
  ZEN_CHECK(troubles_of("you\nagents\n").find("row 2: nothing is left over") != std::string::npos);
  ZEN_CHECK(troubles_of("split sideways 500\n  you\n  you\n").find("row 3: `you` stands somewhere already") != std::string::npos);
  ZEN_CHECK(troubles_of("split down\n  you\n  letters show=many size=3\n").find("`letters` has no option `size`") != std::string::npos);
  ZEN_CHECK(troubles_of("buttons = maybe\nyou").find("row 1") != std::string::npos);
  std::string deep;
  for (int i = 0; i < 300; ++i) deep += std::string(std::size_t(i), ' ') + "split across 50\n";
  (void)troubles_of(deep);
}

ZEN_TEST("whatever is done to it, there is one line to type at, and no room is lost") {
  std::mt19937 any(7);
  Arrangement a;
  for (int i = 0; i < 20'000; ++i) {
    const auto all = a.boxes(room, 0);
    const int place = all[any() % all.size()].place;
    const char* kinds[] = {"agents", "letters", "status", "decisions", "choose", "you"};
    switch (any() % 6) {
    case 0: case 1: (void)a.split(place, any() % 2, kinds[any() % 5]); break;
    case 2: (void)a.close(place); break;
    case 3: (void)a.move_line(place, Way(any() % 4), double(any() % 40)); break;
    case 4: a.put(place, kinds[any() % 6]); break;
    default: if (const int to = a.beside(place, Way(any() % 4)); to >= 0) ZEN_CHECK(a.has(to));
    }
    if (!sound(a)) return ZEN_CHECK(!"it is whole");
    if (i % 97 == 0) ZEN_CHECK_SAME(Arrangement::from_text(a.to_text(), "", nullptr).to_text(), a.to_text());
  }
}
