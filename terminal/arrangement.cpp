#include "arrangement.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <cmath>
#include <format>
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
      {"alone", "your line alone", "you\n"},
  };
  return all;
}

Arrangement::Arrangement() : _nodes{Node{.place = 1, .what = "you", .set = {}}}, _next(2) {}

Arrangement Arrangement::usual() {
  return from_text(faces().front().rows, "", nullptr);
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
    if (was >= 0) std::swap(_nodes[std::size_t(was)].what, _nodes[std::size_t(at)].what), std::swap(_nodes[std::size_t(was)].set, _nodes[std::size_t(at)].set);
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
  return true;
}

bool Arrangement::move_line(int place, Way way, double by) {
  const bool down = way == Way::Up || way == Way::Down;
  for (int at = find(place); at >= 0; at = _nodes[std::size_t(at)].up) {
    Node& n = _nodes[std::size_t(at)];
    if (n.place > 0 || n.down != down) continue;
    const double was = n.share;
    n.share = std::clamp(std::round(n.share + (way == Way::Right || way == Way::Down ? by : -by)), 10.0, 90.0);
    return n.share != was;
  }
  return false;
}

void Arrangement::lay(int node, const Rectangle& room, double between, std::vector<Put>& out) const {
  const Node& n = _nodes[std::size_t(node)];
  if (n.place > 0) return void(here(node) ? out.push_back({n.place, room}) : void());
  if (!elsewhere.empty() && here(n.a) != here(n.b)) return lay(here(n.a) ? n.a : n.b, room, between, out); // one has the room of both
  Rectangle a = room, b = room;
  if (n.down) {
    a.height = std::round((room.height - between) * n.share / 100);
    b.y = a.bottom() + between, b.height = std::max(0.0, room.bottom() - b.y);
  } else {
    a.width = std::round((room.width - between) * n.share / 100);
    b.x = a.right() + between, b.width = std::max(0.0, room.right() - b.x);
  }
  lay(n.a, a, between, out), lay(n.b, b, between, out);
}
bool Arrangement::here(int node) const {
  const Node& n = _nodes[std::size_t(node)];
  return n.place > 0 ? !elsewhere.contains(n.place) : here(n.a) || here(n.b);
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
std::vector<Arrangement::Put> Arrangement::boxes(const Rectangle& room, double between) const {
  std::vector<Put> out;
  lay(_root, room, between, out);
  return out;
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
int Arrangement::number(int place, const std::string& name) const { return std::max(1, std::atoi(option(place, name).c_str())); }
void Arrangement::set(int place, const std::string& name, const std::string& value) {
  const int at = find(place);
  if (at < 0) return;
  if (value.empty()) _nodes[std::size_t(at)].set.erase(name);
  else _nodes[std::size_t(at)].set[name] = value;
}

// ---- as a file ----

void Arrangement::write(int node, int deep, std::string& out) const {
  const Node& n = _nodes[std::size_t(node)];
  out += std::string(std::size_t(deep) * 2, ' ');
  if (n.place > 0) {
    out += n.what;
    for (const auto& [name, value] : n.set) out += "  " + name + "=" + value;
    out += "\n";
    return;
  }
  out += std::format("split {} {:.0f}\n", n.down ? "down" : "across", n.share);
  write(n.a, deep + 1, out), write(n.b, deep + 1, out);
}
std::string Arrangement::to_text(const std::string& about) const {
  std::string out;
  std::stringstream all(about);
  for (std::string row; std::getline(all, row);) out += "# " + row + "\n";
  out += std::string("buttons = ") + (buttons ? "yes" : "no") + "\n";
  write(_root, 0, out);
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
      const double share = r.words.size() > 2 ? std::atof(r.words[2].c_str()) : 50;
      if (share < 10 || share > 90) wrong(r.number, "the first of two has from 10 to 90 of a hundred");
      n.share = std::clamp(share >= 1 ? std::round(share) : 50, 10.0, 90.0);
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
      else if (is == kind->options.end()) wrong(r.number, "`" + word + "` has no option `" + harmless(option) + "`");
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
  return out;
}

} // namespace terminal
