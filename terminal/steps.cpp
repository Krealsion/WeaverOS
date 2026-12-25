#include "steps.hpp"

#include <utility>

namespace terminal {

namespace {
bool same(Arrangement a, const Arrangement& b) { return a.buttons = b.buttons, a == b; }
void become(Arrangement& now, const Arrangement& to) {
  const bool buttons = now.buttons;
  now = to, now.buttons = buttons;
}
} // namespace

void Steps::add(Step step) {
  _all.resize(_at); // from here on it went otherwise
  _all.push_back(std::move(step));
  if (_all.size() > most) _all.erase(_all.begin());
  _at = _all.size();
}

void Steps::did(std::string name, const Arrangement& before, const Arrangement& now, const std::string& run, Clock::time_point at) {
  if (same(before, now)) return;
  if (goes_on(run, at)) return void((_all.back().after = now, _all.back().at = at));
  add({.name = std::move(name), .run = run, .before = before, .after = now, .at = at});
}
void Steps::did(std::string name, const Arrangement& places, const Colouring& before, const Colouring& now, const std::string& run, Clock::time_point at) {
  if (before == now) return;
  if (goes_on(run, at) && _all.back().is) return void((_all.back().is = now, _all.back().at = at));
  add({.name = std::move(name), .run = run, .before = places, .after = places, .was = before, .is = now, .at = at});
}

bool Steps::back(Arrangement& now, std::string* name, std::optional<Colouring>* colour) {
  if (_at == 0) return false;
  const Step& s = _all[--_at];
  if (colour) *colour = s.was;
  return become(now, s.before), *name = s.name, true;
}
bool Steps::forth(Arrangement& now, std::string* name, std::optional<Colouring>* colour) {
  if (_at == _all.size()) return false;
  const Step& s = _all[_at++];
  if (colour) *colour = s.is;
  return become(now, s.after), *name = s.name, true;
}

std::string called(const Arrangement& a, int place) {
  const std::string& what = a.what(place);
  if (what == "choose") return "an empty place";
  const WidgetKind* kind = widget_named(what);
  return kind ? kind->name : what;
}

} // namespace terminal
