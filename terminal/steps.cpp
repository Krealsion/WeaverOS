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

void Steps::did(std::string name, const Arrangement& before, const Arrangement& now, const std::string& run, Clock::time_point at) {
  if (same(before, now)) return;
  if (!run.empty() && _at > 0 && _at == _all.size() && _all.back().run == run && at - _all.back().at < one_go) {
    _all.back().after = now, _all.back().at = at;
    return;
  }
  _all.resize(_at); // from here on it went otherwise
  _all.push_back({std::move(name), run, before, now, at});
  if (_all.size() > most) _all.erase(_all.begin());
  _at = _all.size();
}

bool Steps::back(Arrangement& now, std::string* name) {
  if (_at == 0) return false;
  const Step& s = _all[--_at];
  return become(now, s.before), *name = s.name, true;
}
bool Steps::forth(Arrangement& now, std::string* name) {
  if (_at == _all.size()) return false;
  const Step& s = _all[_at++];
  return become(now, s.after), *name = s.name, true;
}

std::string called(const Arrangement& a, int place) {
  const std::string& what = a.what(place);
  if (what == "choose") return "an empty place";
  const WidgetKind* kind = widget_named(what);
  return kind ? kind->name : what;
}

} // namespace terminal
