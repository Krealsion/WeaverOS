#include "arrangement.hpp"
#include "look.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <map>
#include <tuple>
#include <sstream>
#include <utility>

namespace terminal {

using zen::Rectangle;

const std::vector<WidgetKind>& widget_kinds() {
  static const std::vector<WidgetKind> all{
      {"you", "You", "where you type, and what was said", {}},
      {"decisions", "Decisions", "the talk with who works for you: what waits for a word of yours, what they have, and what came of it",
       {{"why", "whether the reason stands under each", "chosen", {"chosen", "all", "none"}},
        {"first", "which come first: what holds something up and then the newest, the newest, or the oldest", "urgent", {"urgent", "new", "old"}},
        {"rows", "how many rows each has that is not chosen", "2", {"1", "2", "4"}},
        {"show", "how many at most", "20", {"5", "10", "20", "50"}},
        {"answered", "whether those that you answered stay in sight until something comes of them", "yes", {"yes", "no"}}}},
      {"agents", "Agents", "who works for you, at what, and how it ended",
       {{"show", "those who work now, those of the last hour besides with the rest as one row, or all", "recent", {"going", "recent", "all"}},
        {"most", "how many at most", "30", {"10", "20", "30", "60"}},
        {"job", "whether what each is at stands beside its name", "yes", {"yes", "no"}},
        {"time", "since when, as a time or as how long ago", "ago", {"ago", "clock", "none"}}}},
      {"letters", "Letters", "what was written to you, the newest first",
       {{"show", "how many at most", "20", {"5", "10", "20", "50"}},
        {"from", "of everybody, or of others alone and not yours", "others", {"others", "all"}},
        {"newest", "whether the newest stands there whole", "whole", {"whole", "short"}},
        {"rows", "how many rows the others have before they are opened", "2", {"1", "2", "4", "8"}},
        {"time", "when each came", "clock", {"ago", "clock", "none"}}}},
      {"status", "Status", "how it stands: the session, what is open, who is here, and what your agent does now",
       {{"open", "whether each open application has a row", "yes", {"yes", "no"}},
        {"guests", "whether those who are here have a row", "yes", {"yes", "no"}},
        {"now", "whether what your agent does now stands there", "yes", {"yes", "no"}},
        {"steps", "whether each application's steps are counted there", "no", {"no", "yes"}}}},
      {"live", "Live", "what an open application keeps, as it is now, and each value of it under your hand", {}},
      {"choose", "Choose", "what is to stand here", {}},
  };
  return all;
}
const WidgetKind* widget_named(const std::string& id) {
  const auto& all = widget_kinds();
  const auto at = std::ranges::find_if(all, [&](const WidgetKind& k) { return id == k.id; });
  return at == all.end() ? nullptr : &*at;
}

const std::vector<Face>& faces() {
  static const std::vector<Face> all{
      {"reading", "what was written to you stands large in the middle, over your line", "split across 27\n  decisions\n  split across 66\n    split down 42\n      letters\n      you\n    split down 60\n      agents\n      status\n"},
      {"tall", "your line has the middle from top to bottom", "split across 27\n  split down 58\n    decisions\n    letters\n  split across 63\n    you\n    split down 62\n      agents\n      status\n"},
      {"deciding", "what waits for you stands large, with your line under it", "split across 70\n  split down 64\n    decisions why=all\n    you\n  split down 50\n    agents\n    letters\n"},
      {"quiet", "your line, and beside it only what waits for you", "split across 70\n  you\n  decisions\n"},
      {"plain", "your line, and beside it what is open and how it stands", "split across 74\n  you\n  status\n"},
      {"alone", "your line alone", "you\n"},
  };
  return all;
}

Arrangement::Arrangement() : _nodes{Node{.place = 1, .what = "you", .set = {}}}, _next(2) {}

Arrangement Arrangement::usual(bool somebody_writes) {
  return from_text(somebody_writes ? faces().front().rows : std::ranges::find(faces(), std::string_view("plain"), [](const Face& f) { return std::string_view(f.name); })->rows, "", nullptr);
}

int Arrangement::find(int place) const {
  for (std::size_t i = 0; i < _nodes.size(); ++i)
    if (place > 0 && _nodes[i].place == place) return int(i);
  return -1;
}
std::size_t Arrangement::count() const { return std::size_t(std::ranges::count_if(_nodes, [](const Node& n) { return n.place > 0; })); }
int Arrangement::you() const {
  const auto at = std::ranges::find_if(_nodes, [](const Node& n) { return n.place > 0 && n.what == "you"; });
  return at == _nodes.end() ? 0 : at->place;
}
bool Arrangement::has(int place) const { return find(place) >= 0; }
const std::string& Arrangement::what(int place) const {
  static const std::string none;
  const int at = find(place);
  return at < 0 ? none : _nodes[std::size_t(at)].what;
}
void Arrangement::put(int place, const std::string& what) {
  const int at = find(place);
  if (at < 0 || !widget_named(what) || _nodes[std::size_t(at)].what == what) return;
  if (what == "you") { // it comes here from where it was, and what was here goes there
    const int was = find(you());
    if (was >= 0) std::swap(_nodes[std::size_t(was)].what, _nodes[std::size_t(at)].what), std::swap(_nodes[std::size_t(was)].set, _nodes[std::size_t(at)].set), _nodes[std::size_t(at)].minimised = false;
    return;
  }
  if (_nodes[std::size_t(at)].what == "you") return;
  _nodes[std::size_t(at)].what = what, _nodes[std::size_t(at)].set.clear();
}

int Arrangement::split(int place, bool down, const std::string& what) {
  const int at = find(place);
  if (at < 0 || count() >= most) return -1;
  const Node was = _nodes[std::size_t(at)];
  Node a = was, b;
  a.up = b.up = at, b.place = _next++, b.what = what;
  _nodes.push_back(std::move(a)), _nodes.push_back(std::move(b));
  Node& n = _nodes[std::size_t(at)];
  n = Node{.place = 0, .down = down, .share = 50, .a = int(_nodes.size()) - 2, .b = int(_nodes.size()) - 1, .up = was.up, .what = {}, .set = {}};
  return _next - 1;
}

bool Arrangement::close(int place) {
  const int at = find(place);
  if (at < 0 || _nodes[std::size_t(at)].what == "you" || _nodes[std::size_t(at)].up < 0) return false;
  const int up = _nodes[std::size_t(at)].up, other = _nodes[std::size_t(up)].a == at ? _nodes[std::size_t(up)].b : _nodes[std::size_t(up)].a, above = _nodes[std::size_t(up)].up;
  // What stood beside it has the room of both.
  Arrangement anew = *this;
  anew._nodes[std::size_t(up)] = _nodes[std::size_t(other)], anew._nodes[std::size_t(up)].up = above;
  for (const int child : {anew._nodes[std::size_t(up)].a, anew._nodes[std::size_t(up)].b})
    if (child >= 0) anew._nodes[std::size_t(child)].up = up;
  // The two that are gone leave no holes.
  std::vector<int> to(_nodes.size(), -1);
  std::vector<Node> kept;
  for (std::size_t i = 0; i < _nodes.size(); ++i)
    if (int(i) != at && int(i) != other) to[i] = int(kept.size()), kept.push_back(anew._nodes[i]);
  for (Node& n : kept)
    for (int* each : {&n.a, &n.b, &n.up})
      if (*each >= 0) *each = to[std::size_t(*each)];
  anew._nodes = std::move(kept), anew._root = to[std::size_t(_root)];
  *this = std::move(anew);
  tidy_joints();
  return true;
}

bool Arrangement::minimised(int place) const {
  const int at = find(place);
  return at >= 0 && _nodes[std::size_t(at)].minimised;
}
bool Arrangement::minimise(int place, bool down) {
  const int at = find(place);
  if (at < 0 || _nodes[std::size_t(at)].what == "you" || _nodes[std::size_t(at)].minimised == down) return false;
  return _nodes[std::size_t(at)].minimised = down, true;
}

void Arrangement::set_beside(int node, Node leaf, Side side, double share) {
  const Node was = _nodes[std::size_t(node)];
  const int other = int(_nodes.size()), mine = other + 1;
  leaf.up = node;
  _nodes.push_back(was), _nodes.push_back(std::move(leaf));
  _nodes[std::size_t(other)].up = node;
  if (was.place == 0) _nodes[std::size_t(was.a)].up = _nodes[std::size_t(was.b)].up = other;
  const bool first = side == Side::Left || side == Side::Above;
  _nodes[std::size_t(node)] = Node{.place = 0, .down = side == Side::Above || side == Side::Below, .share = std::clamp(first ? share : 100 - share, least_share, most_share),
                                   .a = first ? mine : other, .b = first ? other : mine, .up = was.up, .what = {}, .set = {}};
}

bool Arrangement::here(int node) const {
  const Node& n = _nodes[std::size_t(node)];
  return n.place > 0 ? !n.minimised && !elsewhere.contains(n.place) : here(n.a) || here(n.b);
}
int Arrangement::alone_in(int node) const {
  for (const Node* n = &_nodes[std::size_t(node)]; n->place == 0 && here(n->a) != here(n->b); n = &_nodes[std::size_t(node)]) node = here(n->a) ? n->a : n->b;
  return node;
}
std::vector<int> Arrangement::places() const {
  std::vector<int> out;
  const auto walk = [&](auto& self, int node) -> void {
    const Node& n = _nodes[std::size_t(node)];
    if (n.place > 0) return out.push_back(n.place);
    self(self, n.a), self(self, n.b);
  };
  return walk(walk, _root), out;
}
void Arrangement::count_from(int first) {
  for (Node& n : _nodes)
    if (n.place > 0) n.place += first;
  _next += first;
}
bool Arrangement::stands(int place, int onto, Side side) const {
  const Rectangle window{0, 0, 1e6, 1e6};
  const auto all = boxes(window, 0);
  const auto mine = std::ranges::find(all, place, &Put::place), other = std::ranges::find(all, onto, &Put::place);
  if (mine == all.end() || (onto && other == all.end())) return false;
  const Rectangle &m = mine->box, &o = onto ? other->box : window;
  const auto same = [](double x, double y) { return std::abs(x - y) < 0.5; };
  const bool across = side == Side::Left || side == Side::Right;
  if (across ? !same(m.y, o.y) || !same(m.height, o.height) : !same(m.x, o.x) || !same(m.width, o.width)) return false;
  if (onto == 0) return side == Side::Left ? same(m.x, 0) : side == Side::Right ? same(m.right(), 1e6) : side == Side::Above ? same(m.y, 0) : same(m.bottom(), 1e6);
  return side == Side::Left ? same(m.right(), o.x) : side == Side::Right ? same(m.x, o.right()) : side == Side::Above ? same(m.bottom(), o.y) : same(m.y, o.bottom());
}

bool Arrangement::move(int place, int onto, Side side, double share) {
  const int at = find(place), to = find(onto);
  if (at < 0 || place == onto || _nodes[std::size_t(at)].what == "you" || (onto && to < 0)) return false;
  if (side == Side::Middle) {
    if (to < 0 || _nodes[std::size_t(to)].what == "you") return false;
    Node &a = _nodes[std::size_t(at)], &b = _nodes[std::size_t(to)];
    return std::swap(a.what, b.what), std::swap(a.set, b.set), std::swap(a.place, b.place), std::swap(a.minimised, b.minimised), true;
  }
  if (stands(place, onto, side)) return false;
  Node leaf = _nodes[std::size_t(at)];
  if (!close(place)) return false;
  return set_beside(onto ? find(onto) : _root, std::move(leaf), side, share), true;
}

int Arrangement::add(const std::string& what, int onto, Side side, double share) {
  const int to = find(onto);
  if (what == "you" || !widget_named(what) || (onto && to < 0)) return -1;
  if (side == Side::Middle) return to < 0 || _nodes[std::size_t(to)].what == "you" ? -1 : (put(onto, what), onto);
  if (count() >= most) return -1;
  const int place = _next++;
  return set_beside(onto ? to : _root, Node{.place = place, .what = what, .set = {}}, side, share), place;
}

std::optional<Arrangement::Drop> Arrangement::drop_at(zen::Vector2 at, const Rectangle& room, double between, const Least& least, double rim, int moving) const {
  if (!room.contains(at)) return std::nullopt;
  const auto nearest = [&](const Rectangle& r, bool in_shares) {
    const double w = in_shares ? r.width : 1, h = in_shares ? r.height : 1;
    std::pair<double, Side> best{(at.x - r.x) / w, Side::Left};
    for (const auto& each : {std::pair{(r.right() - at.x) / w, Side::Right}, {(at.y - r.y) / h, Side::Above}, {(r.bottom() - at.y) / h, Side::Below}})
      if (each.first < best.first) best = each;
    return best;
  };
  const auto all = boxes(room, between, least);
  if (const auto [far, side] = nearest(room, false); far < rim && all.size() > 2) return Drop{0, side};
  // The one it is over; on a line, the one that is nearest.
  const Put* over = nullptr;
  double least_far = 1e18;
  for (const Put& p : all) {
    if (p.away) continue;
    const double x = std::clamp(at.x, p.box.x, p.box.right()) - at.x, y = std::clamp(at.y, p.box.y, p.box.bottom()) - at.y;
    if (const double far = x * x + y * y; far < least_far) least_far = far, over = &p;
  }
  if (!over || over->place == moving) return std::nullopt;
  const auto [far, side] = nearest(over->box, true);
  return Drop{over->place, far < 0.25 || what(over->place) == "you" ? side : Side::Middle};
}

namespace {
/// Two places behind the point: on a screen of 5000 pixels that is a quarter of one, so that each pixel can be meant.
double share_as_kept(double share) { return std::clamp(std::round(share * 100) / 100, Arrangement::least_share, Arrangement::most_share); }
} // namespace

int Arrangement::line_of(int place, Way way) const {
  const bool down = way == Way::Up || way == Way::Down;
  for (int at = find(place); at >= 0; at = _nodes[std::size_t(at)].up)
    if (const Node& n = _nodes[std::size_t(at)]; n.place == 0 && n.down == down && here(n.a) && here(n.b)) return at;
  return -1;
}
bool Arrangement::line_to(const std::vector<Line>& lines, int line, double at) {
  const auto mine = std::ranges::find(lines, line, &Line::id);
  if (mine == lines.end() || line < 0 || std::size_t(line) >= _nodes.size() || _nodes[std::size_t(line)].place > 0) return false;
  const Arrangement was = *this;
  std::vector<int> all = joined(line);
  all.push_back(line);
  const double goes = std::clamp(at, mine->from, std::max(mine->from, mine->to));
  for (const Line& l : lines) {
    if (std::ranges::find(all, l.id) == all.end()) continue;
    const double room = l.down ? l.room.height - l.gap.height : l.room.width - l.gap.width, to = std::clamp(goes, l.from, std::max(l.from, l.to)) - (l.down ? l.room.y : l.room.x);
    if (room <= 0) continue;
    double& share = _nodes[std::size_t(l.id)].share;
    share = share_as_kept(to / room * 100);
    for (const double meant : {50.0, 100.0 / 3, 200.0 / 3}) // where that is this very pixel, it is so in a window of another size too
      if (std::round(room * meant / 100) == to) share = share_as_kept(meant);
  }
  return !(*this == was);
}

std::vector<int> Arrangement::joined(int line) const {
  std::vector<int> out;
  if (line < 0 || std::size_t(line) >= _nodes.size() || !_nodes[std::size_t(line)].joint) return out;
  for (std::size_t i = 0; i < _nodes.size(); ++i)
    if (int(i) != line && _nodes[i].joint == _nodes[std::size_t(line)].joint) out.push_back(int(i));
  return out;
}
bool Arrangement::can_join(int line, int other) const {
  std::vector<int> mine = joined(line), theirs = joined(other);
  if (line == other || std::ranges::find(mine, other) != mine.end()) return false;
  mine.push_back(line), theirs.push_back(other);
  // Each of them with each of the others: two that are in line with a third can lie beside one another for good.
  for (const int a : mine) {
    const std::vector<int> can = in_reach_of(a);
    for (const int b : theirs)
      if (std::ranges::find(can, b) == can.end()) return false;
  }
  return true;
}
bool Arrangement::join(int line, int other) {
  if (!can_join(line, other)) return false;
  int most_joint = 0;
  for (const Node& n : _nodes) most_joint = std::max(most_joint, n.joint);
  const int mine = _nodes[std::size_t(line)].joint, theirs = _nodes[std::size_t(other)].joint, now = theirs ? theirs : mine ? mine : most_joint + 1;
  for (Node& n : _nodes)
    if (mine && n.joint == mine) n.joint = now; // those that were joined to it come along
  _nodes[std::size_t(line)].joint = _nodes[std::size_t(other)].joint = now;
  return true;
}
bool Arrangement::part(const std::vector<Line>& lines, int line) {
  if (joined(line).empty()) return false;
  // Only the first of them says where they stand, so the others are told first; else one would jump as it is let go.
  if (const auto mine = std::ranges::find(lines, line, &Line::id); mine != lines.end()) (void)line_to(lines, line, mine->at());
  _nodes[std::size_t(line)].joint = 0;
  return tidy_joints(), true;
}
void Arrangement::tidy_joints() {
  for (std::size_t i = 0; i < _nodes.size(); ++i) {
    if (!_nodes[i].joint) continue;
    if (_nodes[i].place > 0) _nodes[i].joint = 0;
    // Each has to be able to stand in line with all that are in it before it.
    const std::vector<int> can = in_reach_of(int(i));
    for (std::size_t k = 0; k < i; ++k)
      if (_nodes[k].joint == _nodes[i].joint && std::ranges::find(can, int(k)) == can.end()) {
        _nodes[i].joint = 0;
        break;
      }
  }
  for (Node& n : _nodes)
    if (n.joint && std::ranges::count(_nodes, n.joint, &Node::joint) < 2) n.joint = 0;
}

bool Arrangement::even(int line) {
  if (line < 0 || std::size_t(line) >= _nodes.size() || _nodes[std::size_t(line)].place > 0) return false;
  const bool down = _nodes[std::size_t(line)].down;
  // Three side by side are a split in a split: how many stand on each side of this line, so many parts it has.
  const auto many = [&](auto& self, int node) -> int {
    const Node& n = _nodes[std::size_t(node)];
    return !here(node) ? 0 : n.place > 0 || n.down != down ? 1 : self(self, n.a) + self(self, n.b);
  };
  Node& n = _nodes[std::size_t(line)];
  const int a = many(many, n.a), b = many(many, n.b);
  if (a == 0 || b == 0) return false;
  const Arrangement was = *this;
  // By itself for a moment, to see where that is; and then those that are joined to it are there too.
  const int joint = std::exchange(n.joint, 0);
  n.share = share_as_kept(100.0 * a / (a + b));
  const std::vector<Line> all = lines({0, 0, 1e6, 1e6}, 0, Least{});
  n.joint = joint;
  if (joint) (void)line_to(all, line, std::ranges::find(all, line, &Line::id)->at());
  return !(*this == was);
}
std::vector<int> Arrangement::in_reach_of(int line) const {
  std::vector<int> out;
  if (line < 0 || std::size_t(line) >= _nodes.size() || _nodes[std::size_t(line)].place > 0) return out;
  const bool down = _nodes[std::size_t(line)].down;
  for (std::size_t i = 0; i < _nodes.size(); ++i) {
    if (_nodes[i].place > 0 || _nodes[i].down != down || int(i) == line) continue;
    // Where the two ways up meet, a line that goes the other way parts them. Else one stands beside the other for good.
    std::vector<int> up;
    for (int at = line; at >= 0; at = _nodes[std::size_t(at)].up) up.push_back(at);
    int at = int(i);
    while (std::ranges::find(up, at) == up.end()) at = _nodes[std::size_t(at)].up;
    if (_nodes[std::size_t(at)].down != down) out.push_back(int(i));
  }
  return out;
}
double Arrangement::share(int line) const { return line >= 0 && std::size_t(line) < _nodes.size() ? _nodes[std::size_t(line)].share : 0; }

void Arrangement::touching(int node, bool down, bool last, std::string& out) const {
  if (!here(node)) return;
  const Node& n = _nodes[std::size_t(node = alone_in(node))];
  if (n.place > 0) {
    const WidgetKind* kind = widget_named(n.what);
    out += (out.empty() ? "" : ", ") + std::string(n.what == "choose" || !kind ? "an empty place" : kind->name);
    return;
  }
  if (n.down != down || !last) touching(n.a, down, last, out);
  if (n.down != down || last) touching(n.b, down, last, out);
}
std::string Arrangement::between(int line) const {
  if (line < 0 || std::size_t(line) >= _nodes.size() || _nodes[std::size_t(line)].place > 0) return {};
  const Node& n = _nodes[std::size_t(line)];
  std::string a, b;
  touching(n.a, n.down, true, a), touching(n.b, n.down, false, b);
  return a + " and " + b;
}

bool Arrangement::has_you(int node) const {
  const Node& n = _nodes[std::size_t(node)];
  return n.place > 0 ? n.what == "you" : has_you(n.a) || has_you(n.b);
}

/// A window that is laid out: what it is laid out with, and what comes of it.
struct Arrangement::Laid {
  double between = 0;
  Least least;
  std::vector<Put>* places = nullptr;
  std::vector<Line>* lines = nullptr;
  std::map<int, double> joints = {}; ///< where those that are joined stand
};

zen::Vector2 Arrangement::need(int node, const Laid& with) const {
  const Node& n = _nodes[std::size_t(alone_in(node))];
  if (n.place > 0) return n.what == "you" ? with.least.you : with.least.title;
  const zen::Vector2 a = need(n.a, with), b = need(n.b, with);
  return n.down ? zen::Vector2{std::max(a.x, b.x), a.y + with.between + b.y} : zen::Vector2{a.x + with.between + b.x, std::max(a.y, b.y)};
}

void Arrangement::lay(int node, const Rectangle& room, Laid& out, bool away) const {
  if (!here(node)) return;
  const Node& n = _nodes[std::size_t(node = alone_in(node))]; // one has the room of both
  if (n.place > 0) {
    if (out.places) out.places->push_back({n.place, room, n.what != "you" && room.height < out.least.open, away});
    return;
  }
  if (away) return lay(n.a, room, out, true), lay(n.b, room, out, true);
  const zen::Vector2 need_a = need(n.a, out), need_b = need(n.b, out);
  const double all = std::max(0.0, (n.down ? room.height : room.width) - out.between);
  double from = n.down ? need_a.y : need_a.x, to = all - (n.down ? need_b.y : need_b.x);
  if (from > to) { // there is no room for both: who types has it, and else the first
    const Rectangle nowhere{room.x, room.y, 0, 0};
    const bool b_has_it = has_you(n.b);
    return lay(n.a, b_has_it ? nowhere : room, out, b_has_it), lay(n.b, b_has_it ? room : nowhere, out, !b_has_it);
  }
  double at = std::clamp(std::round(all * n.share / 100), from, to);
  if (const auto joint = out.joints.find(n.joint); n.joint && joint != out.joints.end()) at = std::clamp(joint->second - (n.down ? room.y : room.x), from, to);
  else if (n.down) { // one that would show no row is its title alone; of two such the second
    const auto folds = [&](int child, double tall) {
      const Node& c = _nodes[std::size_t(alone_in(child))];
      return c.place > 0 && c.what != "you" && tall < out.least.open;
    };
    if (folds(n.b, all - at)) at = std::max(at, all - out.least.title.y);
    else if (folds(n.a, at)) at = std::min(at, out.least.title.y);
  }
  Rectangle a = room, b = room, gap = room;
  if (n.down) a.height = at, gap.y = a.bottom(), gap.height = out.between, b.y = gap.y + out.between, b.height = std::max(0.0, room.bottom() - b.y);
  else a.width = at, gap.x = a.right(), gap.width = out.between, b.x = gap.x + out.between, b.width = std::max(0.0, room.right() - b.x);
  if (out.lines) out.lines->push_back({node, n.down, gap, room, (n.down ? room.y : room.x) + from, (n.down ? room.y : room.x) + to});
  lay(n.a, a, out), lay(n.b, b, out);
}
void Arrangement::lay_all(const Rectangle& room, double between, const Least& least, std::vector<Put>* places, std::vector<Line>* lines) const {
  // Lines that are joined stand where the first of them does, as near to it as all of them may. The room of one can hang on
  // where another joint is, so it is looked at until nothing moves any more. Where another line leaves no spot that all of them
  // can have, each goes as near as it may, and they are in line again when there is one.
  std::vector<Line> all;
  Laid laid{between, least, nullptr, &all, {}};
  for (int round = 0; round < 60; ++round) { // one at a time: two whose limits hang on each other would swing for ever
    all.clear();
    lay(_root, room, laid);
    std::map<int, double> want;
    std::map<int, std::pair<double, double>> may;
    for (const Line& l : all)
      if (const int joint = _nodes[std::size_t(l.id)].joint) {
        const auto [it, first] = may.try_emplace(joint, l.from, l.to);
        it->second = {std::max(it->second.first, l.from), std::min(it->second.second, l.to)};
        if (first) want[joint] = (l.down ? l.room.y : l.room.x) + std::round((l.down ? l.room.height - l.gap.height : l.room.width - l.gap.width) * _nodes[std::size_t(l.id)].share / 100);
      }
    std::erase_if(may, [](const auto& each) { return each.second.first > each.second.second; });
    for (auto& [joint, at] : want)
      if (const auto is = may.find(joint); is != may.end()) at = std::clamp(at, is->second.first, is->second.second);
    for (Line& l : all)
      if (const auto is = may.find(_nodes[std::size_t(l.id)].joint); is != may.end()) std::tie(l.from, l.to) = is->second;
    bool still = true;
    for (const Line& l : all) {
      const auto is = want.find(_nodes[std::size_t(l.id)].joint);
      if (is == want.end()) continue;
      if (const auto had = laid.joints.find(is->first); had != laid.joints.end() && had->second == is->second) continue;
      laid.joints[is->first] = is->second, still = false;
      break;
    }
    if (still) break;
  }
  if (lines) *lines = std::move(all);
  if (places) laid.places = places, laid.lines = nullptr, lay(_root, room, laid);
}
std::vector<Arrangement::Put> Arrangement::boxes(const Rectangle& room, double between, const Least& least) const {
  std::vector<Put> out;
  return lay_all(room, between, least, &out, nullptr), out;
}
std::vector<Arrangement::Line> Arrangement::lines(const Rectangle& room, double between, const Least& least) const {
  std::vector<Line> out;
  return lay_all(room, between, least, nullptr, &out), out;
}

int Arrangement::beside(int place, Way way) const {
  const auto all = boxes({0, 0, 1000, 1000}, 0);
  const auto here = std::ranges::find(all, place, &Put::place);
  if (here == all.end()) return -1;
  const Rectangle& h = here->box;
  int best = -1;
  double least = 1e9;
  for (const Put& p : all) {
    if (p.place == place) continue;
    const Rectangle& r = p.box;
    const double away = way == Way::Left ? h.x - r.right() : way == Way::Right ? r.x - h.right() : way == Way::Up ? h.y - r.bottom() : r.y - h.bottom();
    if (away < -2) continue;
    const bool across = way == Way::Left || way == Way::Right;
    const double shared = across ? std::min(h.bottom(), r.bottom()) - std::max(h.y, r.y) : std::min(h.right(), r.right()) - std::max(h.x, r.x);
    if (shared <= 1) continue;
    // The nearest; of those as near, the one that lies more in the middle of this one.
    const double off = across ? std::abs(r.center().y - h.center().y) : std::abs(r.center().x - h.center().x);
    if (const double worth = away * 10 + off; worth < least) least = worth, best = p.place;
  }
  return best;
}

std::string Arrangement::option(int place, const std::string& name) const {
  const int at = find(place);
  if (at < 0) return {};
  const Node& n = _nodes[std::size_t(at)];
  if (const auto is = n.set.find(name); is != n.set.end()) return is->second;
  if (const WidgetKind* k = widget_named(n.what))
    for (const WidgetOption& o : k->options)
      if (name == o.name) return o.value;
  return {};
}
namespace {
constexpr std::string_view colour_of = "color.";
bool is_colour(const std::string& option, const std::string& value) {
  const std::string_view name = std::string_view(option).substr(colour_of.size());
  return name != "rounded" && std::ranges::any_of(look_names(), [&](const LookName& n) { return name == n.name; }) && value.size() == 7 && value[0] == '#' && value.find_first_not_of("0123456789abcdef", 1) == std::string::npos;
}
} // namespace
std::vector<std::pair<std::string, std::string>> Arrangement::colours(int place) const {
  std::vector<std::pair<std::string, std::string>> out;
  const int at = place > 0 ? find(place) : -1;
  const auto edge = edges.find(place);
  if (at >= 0 || edge != edges.end())
    for (const auto& [name, value] : at >= 0 ? _nodes[std::size_t(at)].set : edge->second)
      if (name.starts_with(colour_of)) out.emplace_back(name.substr(colour_of.size()), value);
  return out;
}
int Arrangement::number(int place, const std::string& name) const { return std::max(1, std::atoi(option(place, name).c_str())); }
void Arrangement::set(int place, const std::string& name, const std::string& value) {
  if (place == top_row || place == foot_bar) {
    if (!value.empty()) return void(edges[place][name] = value);
    edges[place].erase(name);
    if (edges[place].empty()) edges.erase(place);
    return;
  }
  const int at = find(place);
  if (at < 0) return;
  if (value.empty()) _nodes[std::size_t(at)].set.erase(name);
  else _nodes[std::size_t(at)].set[name] = value;
}

// ---- as a file ----

namespace {
/// "26" or "26.4", whatever a PC's own way of writing numbers is.
bool number_of(const std::string& words, double* out) {
  const auto [end, wrong] = std::from_chars(words.data(), words.data() + words.size(), *out);
  return wrong == std::errc{} && end == words.data() + words.size() && std::isfinite(*out);
}
} // namespace

void Arrangement::write(int node, int deep, std::string& out) const {
  const Node& n = _nodes[std::size_t(node)];
  out += std::string(std::size_t(deep) * 2, ' ');
  if (n.place > 0) {
    out += n.what;
    for (const auto& [name, value] : n.set) out += "  " + name + "=" + value;
    if (n.minimised) out += "  minimised=yes";
    out += "\n";
    return;
  }
  out += std::format("split {} {:.6g}", n.down ? "down" : "across", n.share);
  if (n.joint) { // numbered as one comes to them, so that the same arrangement is the same file
    std::vector<int> seen;
    const auto look = [&](auto& self, int at) -> void {
      const Node& each = _nodes[std::size_t(at)];
      if (each.place > 0) return;
      if (each.joint && std::ranges::find(seen, each.joint) == seen.end()) seen.push_back(each.joint);
      self(self, each.a), self(self, each.b);
    };
    look(look, _root);
    out += std::format("  joint={}", std::ranges::find(seen, n.joint) - seen.begin() + 1);
  }
  out += "\n";
  write(n.a, deep + 1, out), write(n.b, deep + 1, out);
}
std::string Arrangement::to_text(const std::string& about) const {
  std::string out;
  std::stringstream all(about);
  for (std::string row; std::getline(all, row);) out += "# " + row + "\n";
  out += std::string("buttons = ") + (buttons ? "yes" : "no") + "\n";
  write(_root, 0, out);
  for (const auto& [name, place] : {std::pair{"top", top_row}, {"bar", foot_bar}})
    if (const auto its = edges.find(place); its != edges.end() && !its->second.empty()) {
      out += name;
      for (const auto& [option, value] : its->second) out += "  " + option + "=" + value;
      out += "\n";
    }
  return out;
}

Arrangement Arrangement::from_text(const std::string& text, const std::string& name, std::vector<std::string>* troubles) {
  struct Row {
    int number;
    std::size_t deep;
    std::vector<std::string> words;
  };
  std::vector<Row> rows;
  Arrangement out;
  out._nodes.clear();
  int number = 0;
  const auto wrong = [&](int row, const std::string& why) {
    if (troubles) troubles->push_back(std::format("{}, row {}: {}", name, row, why));
  };
  std::stringstream all(text);
  for (std::string line; std::getline(all, line);) {
    ++number;
    if (line.starts_with("\xef\xbb\xbf")) line.erase(0, 3);
    std::size_t deep = 0, at = 0;
    for (; at < line.size() && (line[at] == ' ' || line[at] == '\t'); ++at) deep += line[at] == '\t' ? 4 : 1;
    std::string words = trimmed(line);
    if (words.empty() || words[0] == '#') continue;
    if (const std::size_t eq = words.find('='); small(words).starts_with("buttons") && eq != std::string::npos) {
      const std::string is = small(trimmed(words.substr(eq + 1)));
      if (is == "yes" || is == "no") out.buttons = is == "yes";
      else wrong(number, "`buttons` is yes or no");
      continue;
    }
    Row r{number, deep, {}};
    std::stringstream parts(words);
    for (std::string part; parts >> part;) r.words.push_back(part);
    if (const std::string first = small(r.words[0]); first == "top" || first == "bar") {
      for (std::size_t i = 1; i < r.words.size(); ++i) {
        const std::string said = small(r.words[i]);
        const std::size_t eq = said.find('=');
        if (eq != std::string::npos && said.starts_with(colour_of) && is_colour(said.substr(0, eq), said.substr(eq + 1))) out.edges[first == "top" ? top_row : foot_bar][said.substr(0, eq)] = said.substr(eq + 1);
        else wrong(number, "`" + first + "` has colours and nothing else, as `color.text=#ffffff`: `" + harmless(r.words[i]) + "` is none");
      }
      continue;
    }
    rows.push_back(std::move(r));
  }

  std::size_t at = 0;
  bool have_you = false;
  int places = 0;
  const auto leaf = [&](const std::string& what, int up) {
    out._nodes.push_back(Node{.place = out._next++, .up = up, .what = what, .set = {}});
    return ++places, int(out._nodes.size()) - 1;
  };
  const auto take = [&](auto& self, int up, std::size_t deeper, bool first) -> int { // deeper: how deep it has to stand at least
    if (at >= rows.size() || (!first && rows[at].deep < deeper)) {
      wrong(at == 0 ? 0 : rows[at - 1].number, "two rows want to stand under a `split`, and one is missing");
      return leaf("choose", up);
    }
    const Row r = rows[at++];
    const std::string word = small(r.words[0]);
    if (word == "split" && places + 2 <= int(most) + 1 && out._nodes.size() < most * 2) {
      Node n;
      n.up = up;
      const std::string way = r.words.size() > 1 ? small(r.words[1]) : "";
      if (way != "across" && way != "down") wrong(r.number, "`split` is `split across 50` or `split down 50`");
      n.down = way == "down";
      double share = 50;
      if (r.words.size() > 2 && !number_of(r.words[2], &share)) wrong(r.number, "`" + harmless(r.words[2]) + "` is no number"), share = 50;
      else if (share < least_share || share > most_share) wrong(r.number, "the first of two has from 1 to 99 of a hundred");
      n.share = share_as_kept(share);
      for (std::size_t i = 3; i < r.words.size(); ++i) {
        double joint = 0;
        const std::string said = small(r.words[i]);
        if (said.starts_with("joint=") && number_of(said.substr(6), &joint) && joint >= 1 && joint <= 99 && joint == std::floor(joint)) n.joint = int(joint);
        else wrong(r.number, "behind the share of a `split` stands `joint=1`, or nothing: `" + harmless(r.words[i]) + "` is neither");
      }
      out._nodes.push_back(n);
      const int me = int(out._nodes.size()) - 1;
      const int a = self(self, me, r.deep + 1, false), b = self(self, me, r.deep + 1, false);
      out._nodes[std::size_t(me)].a = a, out._nodes[std::size_t(me)].b = b;
      return me;
    }
    const WidgetKind* kind = widget_named(word);
    std::string what = word;
    if (!kind) wrong(r.number, "there is nothing called `" + harmless(r.words[0]) + "` to stand in a place: you, decisions, agents, letters or status"), what = "choose";
    else if (word == "you" && std::exchange(have_you, true)) wrong(r.number, "`you` stands somewhere already, and there is one"), what = "choose";
    const int me = leaf(what, up);
    for (std::size_t i = 1; kind && i < r.words.size(); ++i) {
      const std::size_t eq = r.words[i].find('=');
      const std::string option = small(r.words[i].substr(0, eq)), value = eq == std::string::npos ? "" : small(r.words[i].substr(eq + 1));
      const auto is = std::ranges::find_if(kind->options, [&](const WidgetOption& o) { return option == o.name; });
      const auto digits = [](const std::string& s) { return !s.empty() && s.size() < 5 && std::ranges::all_of(s, [](char c) { return c >= '0' && c <= '9'; }); };
      if (option == "window" && digits(value) && word != "you") out._nodes[std::size_t(me)].set[option] = value; // windows.hpp
      else if (option.starts_with(colour_of)) {
        if (is_colour(option, value)) out._nodes[std::size_t(me)].set[option] = value;
        else wrong(r.number, "`" + harmless(r.words[i]) + "` is no colour of a place: `color.panel=#14202c` is one, with any name that a theme has");
      } else if (option == "minimised" && word != "you") {
        if (value == "yes" || value == "no") out._nodes[std::size_t(me)].minimised = value == "yes";
        else wrong(r.number, "`minimised` is yes or no");
      } else if (is == kind->options.end()) wrong(r.number, "`" + word + "` has no option `" + harmless(option) + "`");
      else if (std::ranges::find(is->one_of, value) == is->one_of.end() && !(digits(is->value) && digits(value))) {
        std::string may;
        for (const std::string& each : is->one_of) may += (may.empty() ? "" : ", ") + each;
        wrong(r.number, "`" + option + "` is one of " + may);
      } else out._nodes[std::size_t(me)].set[option] = value;
    }
    return me;
  };
  if (rows.empty()) {
    out._nodes.push_back(Node{.place = out._next++, .what = "you", .set = {}});
    return out;
  }
  out._root = take(take, -1, 0, true);
  if (at < rows.size()) wrong(rows[at].number, "nothing is left over for this row: what stands in a `split` is set in under it");
  if (!have_you) {
    // Somewhere one has to type.
    if (!rows.empty()) wrong(rows.front().number, "there is no row `you`, so it stands at the bottom");
    Node top{.place = 0, .down = true, .share = 60, .a = out._root, .b = int(out._nodes.size()) + 1, .up = -1, .what = {}, .set = {}};
    out._nodes.push_back(top);
    const int me = int(out._nodes.size()) - 1;
    out._nodes[std::size_t(out._root)].up = me;
    out._nodes.push_back(Node{.place = out._next++, .up = me, .what = "you", .set = {}});
    out._root = me;
  }
  const std::vector<Node> said = out._nodes;
  out.tidy_joints();
  for (std::size_t i = 0; i < said.size(); ++i)
    if (said[i].joint && !out._nodes[i].joint) {
      wrong(0, std::format("no other line stands in line with the one that has joint={}", said[i].joint));
      break;
    }
  return out;
}

} // namespace terminal
