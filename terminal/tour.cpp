#include "tour.hpp"
#include "line_words.hpp"

#include <zengine/assets.hpp>
#include <zengine/kept.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iterator>

namespace terminal {

using zen::Kept;
using zen::Rectangle;
namespace fs = std::filesystem;
using Done = TourStep::Done;

namespace {
constexpr std::uintmax_t most_file = 1u << 20;

std::optional<Kept> read_json(const fs::path& file) {
  std::error_code none;
  if (const auto size = fs::file_size(file, none); none || size > most_file) return std::nullopt;
  std::ifstream in(file, std::ios::binary);
  auto out = Kept::from_text(std::string(std::istreambuf_iterator<char>(in), {}));
  return out && out->map() ? out : std::nullopt;
}
std::string text(const Kept& in, const char* name, bool lines = false) {
  const Kept* v = in.find(name);
  return v && v->as_text() ? harmless(zen::detail::whole_text(*v->as_text()), lines) : std::string{};
}
bool yes(const Kept& in, const char* name) {
  const Kept* v = in.find(name);
  return v && v->as_bool().value_or(false);
}
std::int64_t whole(const Kept& in, const char* name) {
  const Kept* v = in.find(name);
  return v ? v->as_whole().value_or(0) : 0;
}
const Kept::List& list(const Kept& in, const char* name) {
  static const Kept::List none;
  const Kept* v = in.find(name);
  return v && v->list() ? *v->list() : none;
}
std::optional<double> number(const std::string& s) {
  double v = 0;
  const auto got = std::from_chars(s.data(), s.data() + s.size(), v);
  return got.ec == std::errc{} && got.ptr == s.data() + s.size() ? std::optional(v) : std::nullopt;
}
} // namespace

Tour Tour::read(const fs::path& file) {
  Tour out;
  const auto all = read_json(file);
  if (!all) return out.wrong = zen::detail::utf8(file) + " cannot be read, so there is no tour", out;
  out.title = text(*all, "title"), out.says = text(*all, "says"), out.game = text(*all, "game"), out.absent = text(*all, "absent"), out.closed = text(*all, "closed"), out.no_net = text(*all, "no-net");
  for (const Kept& r : list(*all, "rooms")) {
    if (!r.map()) continue;
    TourRoom room{.id = text(r, "id"), .title = text(r, "title"), .aside = text(r, "game") == "aside"};
    for (const Kept& s : list(r, "steps")) {
      const Kept* done = s.map() ? s.find("done") : nullptr;
      if (!done || !done->map()) return out.rooms.clear(), out.wrong = "room " + room.id + " of the tour has a step that nothing ends", out;
      TourStep step{.say = text(s, "say"), .so = text(s, "so"), .had = text(s, "had"), .lacks = text(s, "lacks"), .away = text(s, "away"), .opens = text(s, "opens"), .live = text(*done, "live"), .is = text(*done, "is")};
      if (const Kept* least = done->find("least")) step.least = double(least->as_whole().value_or(0));
      step.other = yes(*done, "other");
      step.done = !step.live.empty() ? Done::Live : yes(*done, "away") ? Done::Away : yes(*done, "anew") ? Done::Anew : yes(*done, "moved") ? Done::Moved : yes(*done, "back") ? Done::Back : yes(*done, "looks") ? Done::Looks : Done::Open;
      room.steps.push_back(std::move(step));
    }
    for (const Kept& w : list(r, "rows"))
      if (w.map()) room.rows.push_back({text(w, "key"), text(w, "say")});
    out.rooms.push_back(std::move(room));
  }
  if (out.rooms.empty()) out.wrong = zen::detail::utf8(file) + " has no rooms";
  return out;
}

int Tour::room(const std::string& called) const {
  if (const auto n = number(called); n && *n == std::floor(*n)) return *n >= 1 && *n <= double(rooms.size()) ? int(*n) - 1 : -1;
  const auto at = std::ranges::find(rooms, small(called), &TourRoom::id);
  return at == rooms.end() ? -1 : int(at - rooms.begin());
}

bool TourStep::is_done(const TourSees& then, const TourSees& now) const {
  switch (done) {
    case Done::Open: return now.open;
    case Done::Away: return now.open && now.ups > then.ups;
    case Done::Anew: return now.open && now.session != 0 && now.session != then.session;
    case Done::Moved: return now.stands != then.stands;
    case Done::Back: return now.stands != then.stands; // as the room began, which is looked at by who knows that
    case Done::Looks: return now.looks != then.looks;
    case Done::Live: break;
  }
  const auto at = now.live.find(live);
  if (!now.open || at == now.live.end()) return false;
  if (other) {
    const auto was = then.live.find(live);
    return was != then.live.end() && was->second != at->second;
  }
  if (!is.empty()) return at->second == is;
  const auto n = number(at->second);
  return n && *n >= least;
}

// ---- kept ----

TourKept TourKept::read(const fs::path& file) {
  TourKept out;
  const auto all = read_json(file);
  if (!all) return out;
  out.on = yes(*all, "on"), out.room = text(*all, "room"), out.step = int(std::clamp<std::int64_t>(whole(*all, "step"), 0, 99)), out.done = yes(*all, "done"), out.said = text(*all, "said"), out.stood = text(*all, "stood", true);
  if (const Kept* t = all->find("then"); t && t->map()) {
    out.then = {.open = yes(*t, "open"), .ups = int(whole(*t, "ups")), .session = whole(*t, "session"), .stands = text(*t, "stands", true), .looks = text(*t, "looks"), .live = {}};
    if (const Kept* live = t->find("live"); live && live->map())
      for (const auto& [path, v] : *live->map())
        if (v.as_text()) out.then.live[path] = *v.as_text();
  }
  if (const auto& g = list(*all, "game"); g.size() == 4) {
    double at[4] = {};
    for (std::size_t i = 0; i < 4; ++i) at[i] = double(g[i].as_whole().value_or(0));
    out.game = {at[0], at[1], at[2], at[3]};
  }
  if (const Kept* b = all->find("before"); b && b->map()) out.before = {true, yes(*b, "had"), yes(*b, "full"), text(*b, "stands", true), text(*b, "theme"), text(*b, "stands_left", true), text(*b, "theme_left")};
  return out;
}
std::string TourKept::to_text() const {
  Kept all(Kept::Map{}), at(Kept::Map{}), live(Kept::Map{});
  all["form"] = std::int64_t(1), all["on"] = on, all["room"] = room, all["step"] = std::int64_t(step), all["done"] = done, all["said"] = said, all["stood"] = stood;
  for (const auto& [path, v] : then.live) live[path] = v;
  at["open"] = then.open, at["ups"] = std::int64_t(then.ups), at["session"] = then.session, at["stands"] = then.stands, at["looks"] = then.looks, at["live"] = std::move(live);
  all["then"] = std::move(at);
  if (game.width > 0) all["game"] = Kept::List{Kept(std::int64_t(game.x)), Kept(std::int64_t(game.y)), Kept(std::int64_t(game.width)), Kept(std::int64_t(game.height))};
  if (before.is) {
    Kept b(Kept::Map{});
    b["had"] = before.had, b["full"] = before.full, b["stands"] = before.stands, b["theme"] = before.theme, b["stands_left"] = before.stands_left, b["theme_left"] = before.theme_left;
    all["before"] = std::move(b);
  }
  return all.to_text() + "\n";
}

// ---- where the game stands ----

Rectangle clear_of(const Rectangle& room, const std::vector<Rectangle>& taken, zen::Vector2 size) {
  // Every free place that cannot be made larger ends, each way, at an edge of the room or of something that is taken.
  std::vector<double> xs{room.x, room.right()}, ys{room.y, room.bottom()};
  for (const Rectangle& t : taken) {
    for (const double x : {t.x, t.right()}) xs.push_back(std::clamp(x, room.x, room.right()));
    for (const double y : {t.y, t.bottom()}) ys.push_back(std::clamp(y, room.y, room.bottom()));
  }
  for (auto* each : {&xs, &ys}) std::ranges::sort(*each), each->erase(std::unique(each->begin(), each->end()), each->end());
  Rectangle best = room;
  double most = -1, area = 0;
  for (const double l : xs)
    for (const double r : xs)
      for (const double t : ys)
        for (const double b : ys) {
          if (r <= l || b <= t) continue;
          const bool free = std::ranges::none_of(taken, [&](const Rectangle& x) { return x.x < r && x.right() > l && x.y < b && x.bottom() > t; });
          if (!free) continue;
          const double by = std::min({1.0, (r - l) / size.x, (b - t) / size.y});
          if (by > most + 1e-9 || (by > most - 1e-9 && (r - l) * (b - t) > area)) most = by, area = (r - l) * (b - t), best = {l, t, r - l, b - t};
        }
  if (most <= 0) most = std::min({1.0, room.width / size.x, room.height / size.y});
  const double w = std::floor(size.x * most), h = std::floor(size.y * most);
  return {std::round(best.x + (best.width - w) / 2), std::round(best.y + (best.height - h) / 2), w, h};
}

std::vector<TourWord> in_words(const std::string& say) {
  using Is = TourWord::Is;
  std::vector<TourWord> out;
  bool close = false; // nothing stands between this one and the one before
  for (std::size_t at = 0; at < say.size();) {
    const char c = say[at];
    if (c == ' ') {
      close = false, ++at;
      continue;
    }
    if (const std::size_t end = c == '`' || c == '*' ? say.find(c, at + 1) : std::string::npos; end != std::string::npos) {
      out.push_back({c == '`' ? Is::Line : Is::Key, say.substr(at + 1, end - at - 1), close}), at = end + 1;
    } else {
      const std::size_t to = std::min(say.find_first_of(" `*", at + 1), say.size());
      out.push_back({Is::Plain, say.substr(at, to - at), close}), at = to;
    }
    close = true;
  }
  return out;
}

} // namespace terminal
