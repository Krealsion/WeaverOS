// What this window does with the alerts that are for its person: it hears of each as it comes, has their button in the row at the
// top, and says once that one was seen. Seen is a letter that somebody opened: by the button, by its key, by `show letter`, or by a
// click or Enter on it in the place with the letters. The writer hears it from the session.

#include "alerts.hpp"
#include "editor.hpp"
#include "line_words.hpp"
#include "terminal.hpp"

#include <zengine/graphics.hpp>

#include <algorithm>
#include <cmath>

namespace terminal {

using namespace zen;
using Clock = std::chrono::steady_clock;

namespace {
constexpr const char* bold = "machine:monospace bold";
const std::string sign = "\xe2\x97\x8f ";
constexpr auto twice = std::chrono::milliseconds(700); ///< a second click right after the first opens no other
std::string text(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Text) ? c->as_text() : std::string{};
}
} // namespace

// ---- the button ----

AlertButton::AlertButton(Shows shows) : _shows(std::move(shows)) {
  shown_when([this] { return !_shows.words().empty(); });
  on_click([this] { _shows.act(); });
}
double AlertButton::before() const { // the key on its cap, as the others in that row have theirs
  const std::string key = _shows.key();
  return key.empty() ? 0 : font(bold)->width(key, theme().text_size) + font(mono)->advance(U'0', theme().text_size) * 1.6;
}
double AlertButton::fit_width(double widest) { return std::min(widest, std::ceil(before() + font(bold)->width(sign + _shows.words(), theme().text_size) + font(mono)->advance(U'0', theme().text_size) * 1.6)); }
double AlertButton::fit_height(double) {
  const double row = font(mono)->line_height(theme().text_size);
  return row + (_shows.buttons() ? std::round(row * 0.22) * 2 : 0);
}
void AlertButton::draw(Graphics& g) {
  const double size = theme().text_size, letter = font(mono)->advance(U'0', size), row = font(mono)->line_height(size);
  g.fill_rectangle(box(), held() ? look().calls_dark : look().calls_dark.mixed(look().calls, _shows.pulse()), std::max(3.0, theme().rounded * 0.6));
  if (hovered()) g.draw_rectangle(box(), look().on_calls, 1, std::max(3.0, theme().rounded * 0.6));
  const auto fixed = g.font(bold);
  const double x = box().x + letter * 0.8, y = std::round(box().y + (box().height - row) / 2);
  if (const std::string key = _shows.key(); !key.empty()) {
    g.fill_rectangle({x - letter * 0.3, y + 1, font(bold)->width(key, size) + letter * 0.6, row - 2}, look().field, 3);
    g.draw_text(key, {x, y}, size, look().on_key);
  }
  g.draw_text(sign + _shows.words(), {x + before(), y}, size, look().on_calls);
}

// ---- which there are ----

void Terminal::look_at_alerts() {
  if (_link && _stood.connected) {
    if (const auto shape = _alerts_old && !_alerts_ask ? _link->shape("living.mail.LookAlerts", 1) : nullptr) { // null as well where the session knows none
      loom::Value v(shape);
      v.set("hears", loom::Cell::boolean(true)).set("tag", loom::Cell::integer(0));
      _alerts_old = false, _asked[_alerts_ask = _link->ask({"living.mail"}, v)] = {"", nullptr, Asked::Why::Alerts, {}};
    }
    // It is asked for while there is one, and not only then: whoever saw it may put the terminal away at once, and no step comes after.
    if (const auto shape = _alerts_all.empty() && _alerts_unsaid.empty() ? nullptr : _link->shape("living.mail.SeeAlert", 1))
      for (const std::int64_t n : std::exchange(_alerts_unsaid, {})) {
        loom::Value v(shape);
        v.set("n", loom::Cell::integer(n)).set("tag", loom::Cell::integer(n));
        _asked[_link->ask({"living.mail"}, v)] = {std::to_string(n), nullptr, Asked::Why::AlertSeen, {}};
      }
  }
  const std::string whose = _options.words("alerts") + "\n" + _settings.prose_to;
  if (whose != _alerts_whose) _alerts_whose = whose, settle_alerts();
}

void Terminal::alerts_heard(const Arrival& a, const Asked& asked) {
  if (asked.why == Asked::Why::AlertSeen) {
    // It may not have been heard: it is said again, which changes nothing where it was. A refusal stands.
    if (a.kind == Arrival::Kind::NotKnown) _alerts_unsaid.insert(std::atoll(asked.label.c_str()));
    return;
  }
  _alerts_ask = 0;
  const loom::Cell* all = a.kind == Arrival::Kind::Answer && a.value ? a.value->get("all") : nullptr;
  if (!all) return void(_alerts_old = _alerts_old || a.kind == Arrival::Kind::NotKnown);
  std::vector<Alert> now;
  for (const loom::Cell& c : all->as_list()) {
    const loom::Value& v = *c.as_message();
    const std::int64_t n = v.get("n")->as_int();
    if (small(text(v, "to")) != small(_settings.name) || small(text(v, "from")) == small(_settings.name) || !text(v, "seen").empty() || _alerts_seen.contains(n)) continue;
    const auto had = std::ranges::find(_alerts_all, n, &Alert::n);
    // One that was there before this window was has waited already.
    now.push_back({n, text(v, "from"), text(v, "text"), had != _alerts_all.end() ? had->since : _alerts_known ? Clock::now() : Clock::now() - waits_long});
  }
  _alerts_all = std::move(now), _alerts_known = true;
  settle_alerts();
}

/// Those of them that the person wants to see as alerts.
void Terminal::settle_alerts() {
  const auto may = who_may_call(_options.words("alerts"), _settings.prose_to);
  std::vector<Alert> now;
  std::ranges::copy_if(_alerts_all, std::back_inserter(now), [&](const Alert& a) { return std::ranges::find(may, small(a.from)) != may.end(); });
  if (_alerts.empty() && !now.empty()) _pulse.begin(Clock::now());
  if (now.size() != _alerts.size()) _pages_old = true;
  _alerts = std::move(now);
  tell_away();
}
void Terminal::tell_away() { _away.now(_link, _settings.name, who_may_call(_options.words("alerts"), _settings.prose_to), _alerts); }

// ---- seen ----

void Terminal::show_alert(std::int64_t n) {
  if (_shown.wants || (_shown.open && Clock::now() - _alert_shown < twice)) return; // it is on its way, or was opened just now and stands there
  if (n == 0 && !_alerts.empty()) n = _alerts.front().n;
  if (n) show_it({.what = ToShow::What::Letter, .n = n});
}

/// Letter `n` was opened: by its button, its key, `show letter`, or a click or Enter on it. One that only stands there, as the newest
/// does in the place with the letters, was not seen by that, wherever the keys are: they stay there also when nobody is.
void Terminal::saw_letter(std::int64_t n) {
  if (std::ranges::find(_alerts_all, n, &Alert::n) == _alerts_all.end()) return;
  _alert_shown = Clock::now(), _alerts_seen.insert(n), _alerts_unsaid.insert(n);
  std::erase_if(_alerts_all, [n](const Alert& a) { return a.n == n; });
  settle_alerts();
}

AlertButton::Shows Terminal::alert_shows() {
  return {[this] { return calls(_alerts); }, [this] { return _full || arrangement().buttons ? _keys.of("alert", _front >= 0) : std::string{}; }, [this] { return _pulse_is; },
          [this] { return arrangement().buttons; }, [this] { show_alert(); }};
}

/// Once in a step: how red it is now.
void Terminal::look_at_pulse(Clock::time_point now) {
  ++_steps;
  if (now - _steps_looked > std::chrono::seconds(2)) _steps_looked = now, _steps_said = {_steps, std::chrono::duration<double>(now.time_since_epoch()).count()};
  if (_alerts.empty()) return;
  const double is = _pulse.at(now);
  _pulses += is != _pulse_is, _pulse_is = is;
  for (auto& [_, own] : _beside)
    if (_pulse.moves(now)) own.window->stirs();
}

} // namespace terminal
