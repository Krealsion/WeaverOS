// A window's places: split, closed, gone through and written down.
#include "arrangement.hpp"

#include <zengine/rehearsal.hpp>

#include <format>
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
      (void)a.line_to(line, at);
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
      (void)a.line_to(line, std::round((wide - 11) * part));
      ZEN_CHECK_SAME(a.share(line.id), share);
      (void)a.line_to(line, std::round((wide - 11) * part) + 1);
      ZEN_CHECK(a.share(line.id) > share);
    }
  }
}

ZEN_TEST("a line goes no further than its sides can give, and none of that is in the shares") {
  Arrangement a = three();
  const auto line = a.lines(room, 11, least)[0];
  ZEN_CHECK_SAME(line.from, 130.0); // Letters' title
  ZEN_CHECK_SAME(line.to, room.width - 11 - 320 - 11 - 130); // You, and Status' title
  (void)a.line_to(line, 5000);
  ZEN_CHECK_SAME(a.lines(room, 11, least)[0].at(), line.to);
  ZEN_CHECK_SAME(box_of(a.boxes(room, 11, least), a, "you").width, 320.0);
  ZEN_CHECK(std::abs(a.share(line.id) - line.to / (room.width - 11) * 100) < 0.01); // so that it is here when the hand comes back
  (void)a.line_to(a.lines(room, 11, least)[0], -5000);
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
    for (const auto& line : tight.lines(room, 11, least)) (void)tight.line_to(line, double(any() % 2000));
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
