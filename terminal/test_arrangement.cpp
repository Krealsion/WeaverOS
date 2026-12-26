// A window's places: split, closed, gone through and written down.
#include "arrangement.hpp"

#include <algorithm>
#include <zengine/rehearsal.hpp>

#include <format>
#include <random>
#include <set>

using namespace terminal;

namespace {
/// The line that lies nearest that way from a place, moved by so many tens of pixels in a window of a thousand.
bool move_line(Arrangement& a, int place, Way way, double by) {
  const auto lines = a.lines({0, 0, 1000, 1000}, 0, Arrangement::Least{});
  const auto is = std::ranges::find(lines, a.line_of(place, way), &Arrangement::Line::id);
  return is != lines.end() && a.line_to(lines, is->id, is->at() + (way == Way::Right || way == Way::Down ? by : -by) * 10);
}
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
  ZEN_CHECK(move_line(a, under, Way::Left, 10));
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
    switch (any() % 7) {
    case 0: case 1: (void)a.split(place, any() % 2, kinds[any() % 5]); break;
    case 2: (void)a.close(place); break;
    case 3: (void)move_line(a, place, Way(any() % 4), double(any() % 40)); break;
    case 4: a.put(place, kinds[any() % 6]); break;
    case 5: if (const auto lines = a.lines(room, 0, {}); !lines.empty()) (void)a.join(lines[any() % lines.size()].id, lines[any() % lines.size()].id); break;
    default: if (const int to = a.beside(place, Way(any() % 4)); to >= 0) ZEN_CHECK(a.has(to));
    }
    if (!sound(a)) return ZEN_CHECK(!"it is whole");
    if (i % 97 == 0) ZEN_CHECK_SAME(Arrangement::from_text(a.to_text(), "", nullptr).to_text(), a.to_text());
  }
}

namespace {
/// Three columns: Letters | You over Agents | Status, on a screen of that size.
Arrangement three() { return Arrangement::from_text("split across 25\n  letters\n  split across 70\n    split down 60\n      you\n      agents\n    status\n", "", nullptr); }
const Arrangement::Least least{{130, 32}, 80, {320, 150}};
zen::Rectangle box_of(const std::vector<Arrangement::Put>& all, const Arrangement& a, const std::string& what) {
  for (const auto& p : all)
    if (a.what(p.place) == what) return p.box;
  return {};
}
} // namespace

ZEN_TEST("a line stands at each pixel that a hand puts it on, and does so again from the file") {
  for (const double wide : {1280.0, 1920.0, 2560.0, 3840.0}) {
    Arrangement a = three();
    const zen::Rectangle all{0, 0, wide, 1040};
    for (double at = 200; at < wide * 0.5; at += 1) {
      const auto line = a.lines(all, 11, least)[0];
      (void)a.line_to({line}, line.id, at);
      if (a.lines(all, 11, least)[0].at() != at) return ZEN_CHECK_SAME(a.lines(all, 11, least)[0].at(), at);
      if (int(at) % 50 == 0) ZEN_CHECK_SAME(Arrangement::from_text(a.to_text(), "", nullptr).lines(all, 11, least)[0].at(), at);
    }
  }
}

ZEN_TEST("a line put on the very pixel of a half or a third is that, and so it is in a window of another size") {
  for (const double wide : {1282.0, 1883.0, 2549.0}) {
    Arrangement a = Arrangement::from_text("split across 40\n  you\n  letters\n", "", nullptr);
    const auto line = a.lines({0, 0, wide, 900}, 11, least)[0];
    for (const auto& [part, share] : {std::pair{0.5, 50.0}, {1.0 / 3, 33.33}, {2.0 / 3, 66.67}}) {
      (void)a.line_to({line}, line.id, std::round((wide - 11) * part));
      ZEN_CHECK_SAME(a.share(line.id), share);
      (void)a.line_to({line}, line.id, std::round((wide - 11) * part) + 1);
      ZEN_CHECK(a.share(line.id) > share);
    }
  }
}

ZEN_TEST("a line goes no further than its sides can give, and none of that is in the shares") {
  Arrangement a = three();
  const auto line = a.lines(room, 11, least)[0];
  ZEN_CHECK_SAME(line.from, 130.0); // Letters' title
  ZEN_CHECK_SAME(line.to, room.width - 11 - 320 - 11 - 130); // You, and Status' title
  (void)a.line_to({line}, line.id, 5000);
  ZEN_CHECK_SAME(a.lines(room, 11, least)[0].at(), line.to);
  ZEN_CHECK_SAME(box_of(a.boxes(room, 11, least), a, "you").width, 320.0);
  ZEN_CHECK(std::abs(a.share(line.id) - line.to / (room.width - 11) * 100) < 0.01); // so that it is here when the hand comes back
  (void)a.line_to(a.lines(room, 11, least), line.id, -5000);
  ZEN_CHECK_SAME(a.lines(room, 11, least)[0].at(), 130.0);
}

ZEN_TEST("in a small window places fold to their titles, one types all the same, and the shares stay") {
  const Arrangement a = Arrangement::usual();
  const std::string was = a.to_text();
  for (double tall = 1400; tall >= 150; tall -= 7)
    for (double wide = 2560; wide >= 420; wide -= 53) {
      const zen::Rectangle all{5, 9, wide, tall};
      const auto puts = a.boxes(all, 11, least);
      const zen::Rectangle you = box_of(puts, a, "you");
      if (you.width < std::min(320.0, wide) || you.height < std::min(150.0, tall)) // all of it, but for the lines
        return ZEN_CHECK_SAME(std::format("{} by {}: {} by {}", wide, tall, you.width, you.height), "room to type");
      for (const auto& p : puts)
        if (p.away ? p.place == a.you() || p.box.width > 0 : p.place != a.you() && (p.box.height < 32 || p.box.width < 130)) return ZEN_CHECK_SAME(std::format("{} by {}: {} by {}", wide, tall, p.box.width, p.box.height), "its title at least, or nothing");
      if (you.x < all.x || you.y < all.y || you.right() > all.right() + 0.5 || you.bottom() > all.bottom() + 0.5) return ZEN_CHECK(!"it is in the window");
      for (const auto& p : puts)
        if (p.place != a.you() && !p.away && (p.folded != (p.box.height < 80) || p.box.overlaps(you))) return ZEN_CHECK(!"what is low is folded, and nothing lies over the line");
    }
  const auto low = a.boxes({0, 0, 1920, 240}, 11, least);
  int folded = 0;
  for (const auto& p : low) folded += p.folded;
  ZEN_CHECK(folded >= 1 && !low[0].folded);
  ZEN_CHECK_SAME(a.to_text(), was);
  Arrangement tight = a; // however it is split
  std::mt19937 any(5);
  for (int i = 0; i < 4000; ++i) {
    const auto all = tight.boxes(room, 11, least);
    const int place = all[any() % all.size()].place;
    if (any() % 3) (void)tight.split(place, any() % 2, "status");
    else (void)tight.close(place);
    for (const auto& line : tight.lines(room, 11, least)) (void)tight.line_to({line}, line.id, double(any() % 2000));
    const zen::Rectangle you = box_of(tight.boxes(room, 11, least), tight, "you");
    if (you.width < 319.5 || you.height < 149.5 || you.right() > 1920.5 || you.bottom() > 1040.5) return ZEN_CHECK_SAME(std::format("{} by {}", you.width, you.height), "room to type, always");
  }
}

ZEN_TEST("of two places one above the other, one that would show no row is its title, and the other has the rest") {
  const auto two = [&](double share, double tall) {
    const Arrangement a = Arrangement::from_text(std::format("split across 50\n  you\n  split down {}\n    letters\n    status\n", share), "", nullptr);
    const auto all = a.boxes({0, 0, 1000, tall}, 10, least);
    return std::format("{} {} {} {}", all[1].box.height, all[1].folded, all[2].box.height, all[2].folded);
  };
  ZEN_CHECK_SAME(two(50, 210), "100 false 100 false");
  ZEN_CHECK_SAME(two(20, 210), "32 true 168 false");
  ZEN_CHECK_SAME(two(70, 210), "168 false 32 true");
  ZEN_CHECK_SAME(two(50, 154), "112 false 32 true"); // neither has room, and the first is given it
  ZEN_CHECK_SAME(two(50, 110), "68 true 32 true");
}

ZEN_TEST("even shares are as many parts as stand on each side") {
  Arrangement a = Arrangement::from_text("split across 80\n  letters\n  split across 20\n    split down 30\n      you\n      agents\n    status\n", "", nullptr);
  const auto lines = a.lines(room, 0, {});
  ZEN_CHECK(a.even(lines[0].id) && a.share(lines[0].id) == 33.33 && !a.even(lines[0].id));
  ZEN_CHECK(a.even(lines[1].id) && a.share(lines[1].id) == 50.0);
  const auto now = a.boxes(room, 0);
  ZEN_CHECK(std::abs(now[0].box.width - 640) < 1 && std::abs(now[3].box.width - 640) < 1);
  ZEN_CHECK_SAME(now[1].box.height, 312.0); // the line that goes across is another matter
}

ZEN_TEST("a line can stand in line with those that are parted from it the other way, and with no other") {
  const Arrangement a = Arrangement::from_text("split down 50\n  split across 30\n    letters\n    split across 50\n      you\n      agents\n  split across 60\n    split down 50\n      status\n      choose\n    decisions\n", "", nullptr);
  const auto lines = a.lines(room, 0, {});
  const auto of = [&](std::size_t i) {
    std::string out;
    for (const int id : a.in_reach_of(lines[i].id)) out += (out.empty() ? "" : "; ") + a.between(id);
    return a.between(lines[i].id) + ": " + out;
  };
  ZEN_CHECK_SAME(of(0), "Letters, You, Agents and Status, Decisions: "); // the one through the window, down
  ZEN_CHECK_SAME(of(1), "Letters and You: Status, an empty place and Decisions"); // and not the one that is right of it for good
  ZEN_CHECK_SAME(of(2), "You and Agents: Status, an empty place and Decisions");
  ZEN_CHECK_SAME(of(3), "Status, an empty place and Decisions: Letters and You; You and Agents");
  ZEN_CHECK_SAME(of(4), "Status and an empty place: ");
}

namespace {
/// Two rows of three, so that lines meet: each is called by the letters beside it.
const char* grid = "split down 50\n  split across 30\n    letters\n    split across 50\n      you\n      agents\n  split across 60\n    split across 50\n      status\n      choose\n    decisions\n";
int line_named(const Arrangement& a, const std::string& between) {
  for (const auto& l : a.lines(room, 0, {}))
    if (a.between(l.id) == between) return l.id;
  return -1;
}
double stands_at(const Arrangement& a, int line, const zen::Rectangle& in, double between = 11, const Arrangement::Least& with = least) {
  const auto all = a.lines(in, between, with);
  const auto is = std::ranges::find(all, line, &Arrangement::Line::id);
  return is == all.end() ? -1 : is->at();
}
const char *letters_you = "Letters and You", *you_agents = "You and Agents", *status_empty = "Status and an empty place", *empty_decisions = "an empty place and Decisions";
} // namespace

ZEN_TEST("lines that are one stand in line and move together, in a window of any size, and so from the file") {
  Arrangement a = Arrangement::from_text(grid, "", nullptr);
  const int top = line_named(a, letters_you), low = line_named(a, status_empty), top2 = line_named(a, you_agents), low2 = line_named(a, empty_decisions);
  ZEN_CHECK(top >= 0 && low >= 0 && top2 >= 0 && low2 >= 0);
  const auto lines = a.lines(room, 11, least);
  ZEN_CHECK(stands_at(a, top, room) != stands_at(a, low, room));
  ZEN_CHECK(a.join(top, low) && a.join(low2, top2) && !a.join(low, top));
  ZEN_CHECK_SAME(std::int64_t(a.joined(top).size()), std::int64_t(1));
  ZEN_CHECK(a.joined(low) == std::vector<int>{top});
  for (const int moved : {top, low, top2, low2}) {
    const auto now = a.lines(room, 11, least);
    const double to = moved == top ? 700 : moved == low ? 640 : moved == top2 ? 1300 : 1240;
    ZEN_CHECK(a.line_to(now, moved, to));
    for (const int each : {moved, a.joined(moved)[0]}) ZEN_CHECK_SAME(stands_at(a, each, room), to);
  }
  const Arrangement again = Arrangement::from_text(a.to_text(), "", nullptr);
  ZEN_CHECK_SAME(again.to_text(), a.to_text());
  ZEN_CHECK(a.to_text().contains("joint=1") && a.to_text().contains("joint=2") && !a.to_text().contains("joint=3"));
  for (const Arrangement* each : std::initializer_list<const Arrangement*>{&a, &again})
    for (double wide = 1000; wide <= 3840; wide += 7) {
      const zen::Rectangle in{3, 5, wide, 900};
      const double one = stands_at(*each, line_named(*each, letters_you), in), two = stands_at(*each, line_named(*each, you_agents), in);
      if (one != stands_at(*each, line_named(*each, status_empty), in) || two != stands_at(*each, line_named(*each, empty_decisions), in) || two < one + 11) return ZEN_CHECK_SAME(std::format("{}: {} {}", wide, one, two), "in line");
    }
}

ZEN_TEST("lines that are one go no further than each of them may") {
  Arrangement a = Arrangement::from_text(grid, "", nullptr);
  const int top = line_named(a, letters_you), low = line_named(a, status_empty);
  const auto alone = a.lines(room, 11, least);
  const auto to_of = [&](const std::vector<Arrangement::Line>& all, int line) { return std::ranges::find(all, line, &Arrangement::Line::id)->to; };
  const double least_to = std::min(to_of(alone, top), to_of(alone, low));
  ZEN_CHECK(to_of(alone, top) != to_of(alone, low));
  (void)a.join(top, low);
  const auto lines = a.lines(room, 11, least);
  ZEN_CHECK_SAME(to_of(lines, top), least_to);
  ZEN_CHECK_SAME(to_of(lines, low), least_to);
  (void)a.line_to(lines, top, 5000);
  ZEN_CHECK_SAME(stands_at(a, top, room), least_to);
  ZEN_CHECK_SAME(stands_at(a, low, room), least_to);
}

ZEN_TEST("where another line leaves them no spot in common they give way, can still be moved, and are in line again afterwards") {
  Arrangement a = Arrangement::from_text(grid, "", nullptr);
  const int top2 = line_named(a, you_agents), low = line_named(a, status_empty), low2 = line_named(a, empty_decisions);
  ZEN_CHECK(a.join(top2, low) && a.line_to(a.lines(room, 11, least), top2, 1000));
  const std::string was = a.to_text();
  ZEN_CHECK(a.line_to(a.lines(room, 11, least), low2, 600));
  ZEN_CHECK_SAME(stands_at(a, top2, room), 1000.0);
  ZEN_CHECK(stands_at(a, low, room) < 600 && stands_at(a, low, room) > 400 && !a.joined(low).empty());
  Arrangement moved = a;
  ZEN_CHECK(moved.line_to(moved.lines(room, 11, least), top2, 1200));
  ZEN_CHECK_SAME(stands_at(moved, top2, room), 1200.0);
  (void)a.line_to(a.lines(room, 11, least), low2, 1400);
  ZEN_CHECK_SAME(stands_at(a, low, room), 1000.0);
  ZEN_CHECK_SAME(stands_at(a, top2, room), 1000.0);
}

ZEN_TEST("only what can stand in line is made one, each with each of the others") {
  Arrangement a = Arrangement::from_text(grid, "", nullptr);
  const std::string was = a.to_text();
  const int top = line_named(a, letters_you), low = line_named(a, status_empty), top2 = line_named(a, you_agents), low2 = line_named(a, empty_decisions);
  ZEN_CHECK(!a.join(top, top2) && !a.join(low, low2) && !a.join(top, top) && !a.join(top, -1) && !a.join(-1, top) && !a.join(99, top) && !a.join(0, top));
  ZEN_CHECK_SAME(a.to_text(), was);
  ZEN_CHECK(a.join(top, low));
  const std::string now = a.to_text();
  ZEN_CHECK(!a.can_join(top2, low) && !a.join(top2, low) && !a.join(low, top2) && a.can_join(top2, low2)); // it lies beside the one that this is one with
  ZEN_CHECK_SAME(a.to_text(), now);
}

ZEN_TEST("one that is taken out of a joint stays where it stands, and two that were one are both free") {
  Arrangement a = Arrangement::from_text(grid, "", nullptr);
  const int top = line_named(a, letters_you), low = line_named(a, status_empty);
  (void)a.join(top, low);
  (void)a.line_to(a.lines(room, 11, least), top, 612);
  const zen::Rectangle other{0, 0, 1311, 900};
  const double at = stands_at(a, low, other);
  ZEN_CHECK(a.part(a.lines(other, 11, least), low) && a.joined(low).empty() && a.joined(top).empty());
  ZEN_CHECK_SAME(stands_at(a, low, other), at);
  ZEN_CHECK_SAME(stands_at(a, top, other), at);
  ZEN_CHECK(!a.to_text().contains("joint") && !a.part(a.lines(other, 11, least), low));
  (void)a.line_to(a.lines(other, 11, least), low, at + 50);
  ZEN_CHECK_SAME(stands_at(a, top, other), at);
  // of three, the two others stay one
  Arrangement b = Arrangement::from_text("split down 30\n  split across 40  joint=4\n    letters\n    agents\n  split down 50\n    split across 45  joint=4\n      you\n      status\n    split across 50  joint=4\n      decisions\n      choose\n", "", nullptr);
  const int mid = line_named(b, "You and Status"), end = line_named(b, "Decisions and an empty place"), first = line_named(b, "Letters and Agents");
  ZEN_CHECK_SAME(std::int64_t(b.joined(mid).size()), std::int64_t(2));
  ZEN_CHECK(b.part(b.lines(room, 11, least), mid) && b.joined(mid).empty() && b.joined(end) == std::vector<int>{first});
}

ZEN_TEST("two joints that are made one are all of them one, and have a number in the file by where they stand") {
  Arrangement a = Arrangement::from_text("split down 25\n  split across 40  joint=9\n    letters\n    agents\n  split down 33\n    split across 45  joint=9\n      you\n      status\n    split down 50\n      split across 50  joint=3\n        decisions\n        choose\n      split across 55  joint=3\n        agents\n        letters\n", "", nullptr);
  const std::string text = a.to_text();
  ZEN_CHECK(text.contains("across 40  joint=1") && text.contains("across 45  joint=1") && text.contains("across 50  joint=2") && text.contains("across 55  joint=2"));
  const int first = line_named(a, "Letters and Agents"), last = line_named(a, "Agents and Letters");
  ZEN_CHECK(a.join(first, last));
  for (const auto& l : a.lines(room, 11, least))
    if (!l.down) ZEN_CHECK(a.joined(l.id).size() == 3 && l.at() == stands_at(a, first, room));
}

ZEN_TEST("even room for one of them is where the others are as well") {
  Arrangement a = Arrangement::from_text(grid, "", nullptr);
  const int top = line_named(a, letters_you), low = line_named(a, status_empty);
  (void)a.join(top, low);
  ZEN_CHECK(a.even(top) && !a.even(top) && a.share(top) == 33.33);
  ZEN_CHECK_SAME(stands_at(a, low, room), stands_at(a, top, room));
  (void)a.line_to(a.lines(room, 11, least), top, 500);
  ZEN_CHECK(a.even(low)); // of its own room, and that is another half than the upper one's
  const double half = std::round((stands_at(a, line_named(a, empty_decisions), room) - 11) / 2);
  ZEN_CHECK(std::abs(stands_at(a, low, room) - half) <= 6 && stands_at(a, top, room) == stands_at(a, low, room));
}

ZEN_TEST("whatever is done to it, what is one can be one, and stands in line where there is room") {
  std::mt19937 any(11);
  Arrangement a = Arrangement::from_text(grid, "", nullptr);
  int joints = 0, in_line = 0;
  for (int i = 0; i < 20'000; ++i) {
    const auto lines = a.lines(room, 0, {});
    const auto all = a.boxes(room, 0);
    const int place = all[any() % all.size()].place, other = all[any() % all.size()].place;
    const auto line = [&] { return lines.empty() ? -1 : lines[any() % lines.size()].id; };
    switch (any() % 10) {
    case 0: case 1: (void)a.split(place, any() % 2, "status"); break;
    case 2: (void)a.close(place); break;
    case 3: (void)a.move(place, other, Side(any() % 5)); break;
    case 4: (void)a.line_to(lines, line(), double(any() % 1920)); break;
    case 5: if (any() % 3 == 0) (void)a.part(lines, line()); break;
    case 6: (void)a.even(line()); break;
    default: (void)a.join(line(), line());
    }
    if (!sound(a)) return ZEN_CHECK(!"it is whole");
    for (const auto& l : a.lines(room, 0, {}))
      for (const int with : a.joined(l.id)) {
        ++joints;
        const auto can = a.in_reach_of(l.id);
        if (std::ranges::find(can, with) == can.end()) return ZEN_CHECK_SAME(a.to_text(), "one only with what it can stand in line with");
        const auto now = a.lines(room, 0, {});
        const auto its = std::ranges::find(now, with, &Arrangement::Line::id);
        if (l.from == its->from && l.to == its->to && ++in_line && stands_at(a, with, room, 0, {}) != l.at()) return ZEN_CHECK_SAME(std::format("{} {}\n{}", l.at(), stands_at(a, with, room, 0, {}), a.to_text()), "in line");
      }
    std::vector<std::string> t;
    if (i % 53 == 0 && (Arrangement::from_text(a.to_text(), "", &t).to_text() != a.to_text() || !t.empty())) return ZEN_CHECK_SAME(a.to_text(), "the same from the file");
    const zen::Rectangle you = box_of(a.boxes(room, 11, least), a, "you");
    if (you.width < 319.5 || you.height < 149.5) return ZEN_CHECK_SAME(std::format("{} by {}\n{}", you.width, you.height, a.to_text()), "room to type, always");
  }
  ZEN_CHECK(joints > 5000 && in_line > joints / 2);
}

ZEN_TEST("a joint in the file that cannot be is said, and all the rest holds") {
  const auto said = [](const std::string& rows) {
    std::vector<std::string> t;
    const Arrangement a = Arrangement::from_text(rows, "full.txt", &t);
    ZEN_CHECK(sound(a));
    return std::to_string(t.size()) + (a.to_text().contains("joint") ? " kept" : " gone");
  };
  ZEN_CHECK_SAME(said("split across 40 joint=1\n  you\n  letters\n"), "1 gone"); // with no other
  ZEN_CHECK_SAME(said("split across 40 joint=1\n  letters\n  split across 40 joint=1\n    you\n    status\n"), "1 gone"); // beside one another for good
  for (const char* no : {"joint=", "joint=0", "joint=-1", "joint=1.5", "joint=x", "joint=100", "joined", "50"}) ZEN_CHECK_SAME(no + (" " + said("split across 40 " + std::string(no) + "\n  you\n  letters\n")), std::string(no) + " 1 gone");
  ZEN_CHECK_SAME(said("split down 50\n  split across 40 joint=7\n    you\n    letters\n  split across 60 joint=7\n    status\n    agents\n"), "0 kept");
}

ZEN_TEST("a line is called by what touches it") {
  const Arrangement a = three();
  const auto lines = a.lines(room, 0, {});
  ZEN_CHECK_SAME(a.between(lines[0].id), "Letters and You, Agents");
  ZEN_CHECK_SAME(a.between(lines[1].id), "You, Agents and Status");
  ZEN_CHECK_SAME(a.between(lines[2].id), "You and Agents");
}

ZEN_TEST("a file from before reads as it did, and one with finer shares is as it was written") {
  std::vector<std::string> t;
  ZEN_CHECK_SAME(Arrangement::from_text("split across 27\n  letters\n  you\n", "", &t).to_text(), "buttons = no\nsplit across 27\n  letters\n  you\n");
  ZEN_CHECK_SAME(Arrangement::from_text("split down 27.35\n  letters\n  you\n", "", &t).to_text(), "buttons = no\nsplit down 27.35\n  letters\n  you\n");
  ZEN_CHECK_SAME(Arrangement::from_text("split across\n  letters\n  you\n", "", &t).to_text(), "buttons = no\nsplit across 50\n  letters\n  you\n");
  ZEN_CHECK(t.empty());
  for (const char* no : {"half", "0", "99.5", "-3", "1e9", "nan", "27,5"}) {
    t.clear();
    const Arrangement a = Arrangement::from_text("split across " + std::string(no) + "\n  letters\n  you\n", "full.txt", &t);
    ZEN_CHECK_SAME(std::string(no) + " " + std::to_string(t.size()), std::string(no) + " 1");
    ZEN_CHECK(sound(a) && a.share(a.lines(room, 0, {})[0].id) >= 1 && a.share(a.lines(room, 0, {})[0].id) <= 99);
  }
}

namespace {
int named(const Arrangement& a, const std::string& what) {
  for (const auto& p : a.boxes(room, 0))
    if (a.what(p.place) == what) return p.place;
  return 0;
}
/// Each by its first letter, row by row as they are written.
std::string rows_of(const Arrangement& a) {
  std::string all = a.to_text();
  return all.substr(all.find('\n') + 1);
}
} // namespace

ZEN_TEST("a place is put beside another, beside all of them, or in exchange, with its options and its number") {
  Arrangement a = three();
  const int letters = named(a, "letters"), status = named(a, "status"), you = a.you();
  a.set(letters, "show", "50");
  ZEN_CHECK(a.move(letters, status, Side::Above, 30) && sound(a));
  ZEN_CHECK_SAME(rows_of(a), "split across 70\n  split down 60\n    you\n    agents\n  split down 30\n    letters  show=50\n    status\n");
  ZEN_CHECK(a.what(letters) == "letters" && a.you() == you);
  ZEN_CHECK(a.move(letters, 0, Side::Below, 20) && sound(a));
  ZEN_CHECK_SAME(rows_of(a), "split down 80\n  split across 70\n    split down 60\n      you\n      agents\n    status\n  letters  show=50\n");
  ZEN_CHECK(a.move(letters, status, Side::Middle) && sound(a));
  ZEN_CHECK_SAME(rows_of(a), "split down 80\n  split across 70\n    split down 60\n      you\n      agents\n    letters  show=50\n  status\n");
  ZEN_CHECK(a.what(letters) == "letters" && a.what(status) == "status");
}

ZEN_TEST("the place where one types is not taken away, nor given for another: the others are put around it") {
  Arrangement a = three();
  const std::string was = a.to_text();
  const int letters = named(a, "letters"), you = a.you();
  for (const Side s : {Side::Left, Side::Right, Side::Above, Side::Below, Side::Middle}) ZEN_CHECK(!a.move(you, letters, s) && !a.move(you, 0, s));
  ZEN_CHECK(!a.move(letters, you, Side::Middle) && a.add("status", you, Side::Middle) == -1 && a.add("you", letters, Side::Left) == -1);
  ZEN_CHECK_SAME(a.to_text(), was);
  ZEN_CHECK(a.move(letters, you, Side::Below) && sound(a) && a.you() == you);
}

ZEN_TEST("where it stands already nothing moves, however that is split") {
  Arrangement a = three();
  const std::string was = a.to_text();
  const int letters = named(a, "letters"), status = named(a, "status"), you = a.you(), agents = named(a, "agents");
  ZEN_CHECK(!a.move(letters, 0, Side::Left) && !a.move(status, 0, Side::Right) && !a.move(agents, you, Side::Below) && !a.move(letters, letters, Side::Left) && !a.move(77, letters, Side::Left) && !a.move(letters, 77, Side::Left));
  ZEN_CHECK_SAME(a.to_text(), was);
  ZEN_CHECK(a.move(letters, you, Side::Left)); // beside that one alone, and not beside both
}

ZEN_TEST("what is new comes where it is put, as long as there is room for one more") {
  Arrangement a;
  const int right = a.add("letters", a.you(), Side::Right, 30);
  ZEN_CHECK(right > 0 && sound(a) && a.add("status", 0, Side::Below, 25) > 0 && sound(a));
  ZEN_CHECK_SAME(rows_of(a), "split down 75\n  split across 70\n    you\n    letters\n  status\n");
  ZEN_CHECK(a.add("agents", right, Side::Middle) == right && a.what(right) == "agents" && a.add("weather", right, Side::Left) == -1);
  while (a.count() < Arrangement::most) ZEN_CHECK(a.add("choose", right, Side::Above) > 0);
  ZEN_CHECK(a.add("choose", right, Side::Above) == -1 && sound(a) && a.move(right, 0, Side::Left) && sound(a) && a.count() == Arrangement::most);
}

ZEN_TEST("where it comes to is told by where the mouse is") {
  const Arrangement a = three(); // Letters to 477, You from 488 to 1488 and down to 617, Agents from 628, Status from 1499
  const auto says = [&](double x, double y, const char* moving = "") {
    const auto d = a.drop_at({x, y}, room, 11, least, 24, named(a, moving));
    if (!d) return std::string("nowhere");
    constexpr const char* sides[] = {"left of ", "right of ", "above ", "below ", "in exchange with "};
    return sides[int(d->side)] + (d->onto ? a.what(d->onto) : "all");
  };
  ZEN_CHECK_SAME(says(240, 520), "in exchange with letters");
  ZEN_CHECK_SAME(says(60, 520), "left of letters");
  ZEN_CHECK_SAME(says(430, 520), "right of letters");
  ZEN_CHECK_SAME(says(240, 120), "above letters");
  ZEN_CHECK_SAME(says(240, 1000), "below letters");
  ZEN_CHECK_SAME(says(23, 520), "left of all");
  ZEN_CHECK_SAME(says(1000, 1030), "below all");
  ZEN_CHECK_SAME(says(1900, 300), "right of all");
  ZEN_CHECK_SAME(says(990, 330), "below you"); // never in exchange
  ZEN_CHECK_SAME(says(980, 290), "above you");
  ZEN_CHECK_SAME(says(481, 520), "right of letters"); // on the line, by the nearer one
  ZEN_CHECK_SAME(says(240, 520, "letters"), "nowhere");
  ZEN_CHECK_SAME(says(-3, 520), "nowhere");
  ZEN_CHECK_SAME(says(10, 520, "letters"), "left of all");
  const Arrangement two = Arrangement::from_text("split across 50\n  letters\n  you\n", "", nullptr); // all of them is that one other
  ZEN_CHECK(two.drop_at({1900, 520}, room, 11, least, 24, named(two, "letters")) == Arrangement::Drop{two.you(), Side::Right});
  // One that has no room in a small window is not met there, wherever the mouse is.
  const Arrangement all = Arrangement::usual();
  bool some = false;
  for (const double tall : {150.0, 170.0, 200.0, 230.0}) {
    const zen::Rectangle small{0, 0, 700, tall};
    const auto puts = all.boxes(small, 11, least);
    for (double x = 0; x < 700; x += 5)
      for (double y = 0; y < tall; y += 5)
        if (const auto d = all.drop_at({x, y}, small, 11, least, 0); d && d->onto) {
          const auto is = std::ranges::find(puts, d->onto, &Arrangement::Put::place);
          if (is->away) return ZEN_CHECK_SAME(std::format("{} {} in {}", x, y, tall), "over one that is there");
        }
    some = some || std::ranges::any_of(puts, &Arrangement::Put::away);
  }
  ZEN_CHECK(some);
}

ZEN_TEST("wherever places are put, all of them are there, one types, and nothing lies over anything") {
  std::mt19937 any(23);
  Arrangement a = three();
  int moved = 0;
  for (int i = 0; i < 20'000; ++i) {
    const auto all = a.boxes(room, 11, least);
    const int place = all[any() % all.size()].place;
    const zen::Vector2 at{double(any() % 1920), double(any() % 1040)};
    const auto drop = a.drop_at(at, room, 11, least, 24, any() % 9 ? place : 0);
    const std::size_t was = a.count();
    if (drop && any() % 9) {
      moved += a.move(place, drop->onto, drop->side, double(any() % 100));
      if (a.count() != was) return ZEN_CHECK(!"as many as before");
    } else if (drop && any() % 2) (void)a.add(any() % 2 ? "status" : "choose", drop->onto, drop->side);
    else if (any() % 5 == 0) (void)a.close(place);
    const auto now = a.boxes(room, 11, least);
    for (const auto& p : now)
      for (const auto& q : now)
        if (&p != &q && !p.away && !q.away && p.box.overlaps(q.box)) return ZEN_CHECK(!"nothing lies over another");
    if (const zen::Rectangle you = box_of(now, a, "you"); !sound(a) || you.width < 319.5 || you.height < 149.5) return ZEN_CHECK(!"it is whole");
    if (i % 97 == 0) ZEN_CHECK_SAME(Arrangement::from_text(a.to_text(), "", nullptr).to_text(), a.to_text());
  }
  ZEN_CHECK(moved > 3000);
}

namespace {
/// Who stands where, in hundredths of a window: "decisions 0,0 27x100".
std::string stood(const Arrangement& a) {
  std::string out;
  for (const auto& p : a.boxes({0, 0, 100, 100}, 0)) out += std::format("{}{} {:.0f},{:.0f} {:.0f}x{:.0f}", out.empty() ? "" : "; ", a.what(p.place), p.box.x, p.box.y, p.box.width, p.box.height);
  return out;
}
} // namespace

ZEN_TEST("what is minimised leaves its room to its neighbours, and comes back to just where it was") {
  struct Case {
    const char *what, *meanwhile;
  };
  const Case cases[] = {
      {"decisions", "letters 0,0 66x42; you 0,42 66x58; agents 66,0 34x60; status 66,60 34x40"},
      {"letters", "decisions 0,0 27x100; you 27,0 48x100; agents 75,0 25x60; status 75,60 25x40"},
      {"agents", "decisions 0,0 27x100; letters 27,0 48x42; you 27,42 48x58; status 75,0 25x100"},
      {"status", "decisions 0,0 27x100; letters 27,0 48x42; you 27,42 48x58; agents 75,0 25x100"},
  };
  for (const Case& c : cases) {
    Arrangement a = Arrangement::usual();
    const std::string was = a.to_text(), first = stood(a);
    const int place = named(a, c.what);
    ZEN_CHECK(a.minimise(place, true) && a.minimised(place) && !a.minimise(place, true) && a.count() == 5 && a.has(place));
    ZEN_CHECK_SAME(stood(a), std::string(c.meanwhile));
    ZEN_CHECK(a.to_text().contains(std::string(c.what) + "  minimised=yes\n") && Arrangement::from_text(a.to_text(), "", nullptr).to_text() == a.to_text());
    ZEN_CHECK(a.minimise(place, false) && !a.minimise(place, false));
    ZEN_CHECK_SAME(a.to_text(), was);
    ZEN_CHECK_SAME(stood(a), first);
  }
}

ZEN_TEST("whatever is moved while it is down, it has its place in the tree still") {
  Arrangement a = Arrangement::usual();
  const int letters = named(a, "letters"), agents = named(a, "agents"), status = named(a, "status"), decisions = named(a, "decisions");
  (void)a.minimise(letters, true);
  (void)a.close(agents); // one goes, a line is moved, another goes under the line where one types, and one changes sides
  const auto lines = a.lines(room, 0, {});
  ZEN_CHECK(lines.size() == 2 && a.line_to(lines, lines[0].id, 960));
  ZEN_CHECK(a.move(status, a.you(), Side::Below) && a.move(decisions, 0, Side::Right, 30));
  ZEN_CHECK_SAME(stood(a), "you 0,0 70x50; status 0,50 70x50; decisions 70,0 30x100");
  (void)a.minimise(letters, false);
  ZEN_CHECK_SAME(stood(a), "letters 0,0 70x42; you 0,42 70x29; status 0,71 70x29; decisions 70,0 30x100"); // over you, with the share it had
}

ZEN_TEST("all but the line where one types can go, and that one never") {
  Arrangement a = Arrangement::usual();
  ZEN_CHECK(!a.minimise(a.you(), true) && !a.minimise(77, true) && !a.minimise(-1, true));
  for (const int place : a.places()) (void)a.minimise(place, true);
  ZEN_CHECK_SAME(stood(a), "you 0,0 100x100");
  const int letters = [&] { for (const int p : a.places()) if (a.what(p) == "letters") return p; return 0; }();
  a.put(letters, "you"); // they change places, and whatever comes there is to be seen
  ZEN_CHECK_SAME(stood(a), "you 0,0 100x42; letters 0,42 100x58");
  std::vector<std::string> t;
  Arrangement b = Arrangement::from_text("split across 50\n  you  minimised=yes\n  letters  minimised=maybe\n", "full.txt", &t);
  ZEN_CHECK(t.size() == 2 && t[0].contains("`you` has no option `minimised`") && t[1].contains("`minimised` is yes or no"));
  ZEN_CHECK_SAME(stood(b), "you 0,0 50x100; letters 50,0 50x100");
}

ZEN_TEST("whatever is done while some are down, one types, no room is lost, and all of them come back") {
  std::mt19937 any(31);
  Arrangement a = Arrangement::usual();
  int downs = 0;
  for (int i = 0; i < 20'000; ++i) {
    const auto seen = a.boxes(room, 11, least);
    const std::vector<int> all = a.places();
    const int place = seen[any() % seen.size()].place, other = seen[any() % seen.size()].place, any_one = all[any() % all.size()];
    switch (any() % 9) {
    case 0: case 1: downs += a.minimise(any_one, true); break;
    case 2: (void)a.minimise(any_one, false); break;
    case 3: (void)a.split(place, any() % 2, "status"); break;
    case 4: (void)a.close(any_one); break;
    case 5: (void)a.move(place, any() % 4 ? other : 0, Side(any() % 5), double(5 + any() % 90)); break;
    case 6: if (const auto lines = a.lines(room, 11, least); !lines.empty()) (void)a.line_to(lines, lines[any() % lines.size()].id, double(any() % 1920)); break;
    case 7: if (const auto lines = a.lines(room, 11, least); !lines.empty()) (void)a.join(lines[any() % lines.size()].id, lines[any() % lines.size()].id); break;
    default: a.put(any_one, any() % 5 ? "agents" : "you");
    }
    const auto now = a.boxes(room, 11, least);
    if (const zen::Rectangle you = box_of(now, a, "you"); you.width < 319.5 || you.height < 149.5) return ZEN_CHECK_SAME(a.to_text(), "room to type");
    double used = 0;
    for (const auto& p : a.boxes(room, 0)) used += p.box.width * p.box.height;
    if (std::abs(used - room.width * room.height) > 1) return ZEN_CHECK_SAME(a.to_text(), "no room is lost");
    if (a.minimised(a.you())) return ZEN_CHECK(!"that one never");
    if (i % 61 == 0) {
      std::vector<std::string> t;
      if (Arrangement::from_text(a.to_text(), "", &t).to_text() != a.to_text() || !t.empty()) return ZEN_CHECK_SAME(a.to_text(), "the same from the file");
      Arrangement back = a;
      for (const int each : back.places()) (void)back.minimise(each, false);
      if (back.boxes(room, 0).size() != back.count()) return ZEN_CHECK_SAME(a.to_text(), "all of them come back");
    }
  }
  ZEN_CHECK(downs > 1000);
}

ZEN_TEST("a colour that is a place's alone stands in its row, goes where it goes, and costs nothing when it is wrong") {
  std::vector<std::string> t;
  Arrangement a = Arrangement::from_text("split across 50\n  you\n  letters  color.panel=#1A2B3C  color.text=#ffffff\ntop  color.faint=#aabbcc\n", "full.txt", &t);
  const int letters = named(a, "letters");
  ZEN_CHECK(t.empty() && a.colours(a.you()).empty() && a.colours(Arrangement::foot_bar).empty());
  ZEN_CHECK_SAME(a.colours(letters).size(), std::size_t(2));
  ZEN_CHECK_SAME(a.colours(letters)[0].first + a.colours(letters)[0].second, "panel#1a2b3c");
  ZEN_CHECK_SAME(a.colours(Arrangement::top_row).at(0).first, "faint");
  ZEN_CHECK_SAME(Arrangement::from_text(a.to_text(), "", &t).to_text(), a.to_text());
  ZEN_CHECK(t.empty() && Arrangement::from_text(a.to_text(), "", nullptr) == a);

  const std::string was = a.to_text();
  a.set(Arrangement::foot_bar, "color.text", "#123456");
  ZEN_CHECK(a.to_text().ends_with("\nbar  color.text=#123456\n") && !(a == Arrangement::from_text(was, "", nullptr)));
  a.set(Arrangement::foot_bar, "color.text", "");
  ZEN_CHECK_SAME(a.to_text(), was);
  ZEN_CHECK(a.move(letters, a.you(), Side::Below) && a.colours(letters).size() == 2);

  const Arrangement b = Arrangement::from_text("split across 50\n  you  color.rounded=#111111\n  letters  color.nothing=#111111  color.text=red  color.accent=#33dd88\ntop  color.text=#12  size=3\nbar\n", "full.txt", &t);
  ZEN_CHECK_SAME(t.size(), std::size_t(5));
  std::string rows;
  for (const std::string& each : t) rows += each.substr(0, each.find(':')) + "; ";
  ZEN_CHECK_SAME(rows, "full.txt, row 4; full.txt, row 4; full.txt, row 2; full.txt, row 3; full.txt, row 3; ");
  ZEN_CHECK(b.count() == 2 && b.colours(named(b, "letters")).size() == 1 && b.colours(Arrangement::top_row).empty() && b.edges.empty());
}
