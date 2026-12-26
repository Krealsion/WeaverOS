#include "alerts.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace terminal {

std::vector<std::string> who_may_call(const std::string& option, const std::string& prose_to) {
  std::vector<std::string> out;
  std::string name;
  for (const char c : option + ",")
    if (c != ',' && c != ' ' && c != '\t') name += c;
    else if (!name.empty()) out.push_back(small(std::exchange(name, {})));
  if (out.empty() && !prose_to.empty()) out.push_back(small(prose_to));
  if (std::ranges::find(out, "nobody") != out.end()) out.clear();
  return out;
}

std::string calls(const std::vector<Alert>& all) {
  if (all.empty()) return {};
  std::vector<std::string> names;
  for (const Alert& a : all)
    if (std::ranges::none_of(names, [&](const std::string& n) { return small(n) == small(a.from); })) names.push_back(a.from);
  std::string who;
  for (std::size_t i = 0; i < names.size() && i < 2; ++i) who += (i ? ", " : "") + harmless(names[i]);
  if (names.size() > 2) who += std::format(" and {} more", names.size() - 2);
  return std::format("{} {} \xc2\xb7 {}", all.size(), all.size() == 1 ? "alert" : "alerts", who);
}

std::string call_in_a_row(const std::string& text, std::size_t most) {
  std::string row;
  for (const char c : text)
    if (c != '\n' && c != '\r' && c != '\t' && c != ' ') row += c;
    else if (!row.empty() && row.back() != ' ') row += ' ';
  if (row.ends_with(' ')) row.pop_back();
  std::size_t at = 0, letters = 0;
  for (; at < row.size(); ++at)
    if ((std::uint8_t(row[at]) & 0xC0) != 0x80 && ++letters > most) break;
  return harmless(row.substr(0, at)) + (at < row.size() ? "\xe2\x80\xa6" : "");
}

void Away::now(const std::shared_ptr<Link>& link, std::string name, std::vector<std::string> may, std::vector<Alert> all) {
  std::lock_guard lock(_m);
  // Never held here: were this the last to let go of a link, it would wait under the lock for the thread that waits for the lock.
  if (_link.owner_before(link) || link.owner_before(_link)) _link = link, _asked = 0;
  _name = std::move(name), _may = std::move(may), _all = std::move(all);
  tell(false);
}
void Away::look() {
  std::shared_ptr<Link> link;
  std::uint64_t asked = 0;
  {
    std::lock_guard lock(_m);
    link = _link.lock(), asked = _asked;
  }
  if (!link) return;
  const Standing stands = link->standing();
  if (!stands.connected || stands.session == asked) return;
  const auto shape = link->shape("living.mail.LookAlerts", 1); // known a moment after it is first asked for
  if (!shape) return;
  loom::Value v(shape);
  v.set("hears", loom::Cell::boolean(true)).set("tag", loom::Cell::integer(0));
  (void)link->ask({"living.mail"}, v);
  std::lock_guard lock(_m);
  if (_link.lock() == link) _asked = stands.session;
}
void Away::came(const Arrival& a) {
  if (!a.value) return;
  const std::string shape = a.value->schema().name();
  const auto text = [](const loom::Value& v, const char* field) {
    const loom::Cell* c = v.get(field);
    return c && c->is(loom::Kind::Text) ? c->as_text() : std::string{};
  };
  const auto number = [](const loom::Value& v) { return v.get("n")->as_int(); };
  std::lock_guard lock(_m);
  const auto has = [&](std::int64_t n) { return std::ranges::find(_all, n, &Alert::n) != _all.end(); };
  const auto wanted = [&](const loom::Value& v) { return std::ranges::find(_may, small(text(v, "from"))) != _may.end(); };
  const bool mail = a.as_role == "living.mail"; // anybody can say a word that looks like it
  if (shape == "living.mail.AlertCame" && mail) {
    if (!wanted(*a.value) || has(number(*a.value))) return;
    _all.push_back({number(*a.value), text(*a.value, "from"), text(*a.value, "text"), {}});
    tell(true);
  } else if (shape == "living.mail.AlertSeen" && mail) {
    if (small(text(*a.value, "by")) != small(_name)) return;
    std::erase_if(_all, [n = number(*a.value)](const Alert& each) { return each.n == n; });
    tell(false);
  } else if (shape == "living.mail.Alerts" && a.kind == Arrival::Kind::Answer) {
    std::vector<Alert> now;
    bool anew = false;
    for (const loom::Cell& c : a.value->get("all")->as_list()) {
      const loom::Value& v = *c.as_message();
      if (small(text(v, "to")) != small(_name) || !text(v, "seen").empty() || !wanted(v)) continue;
      anew = anew || !has(number(v)), now.push_back({number(v), text(v, "from"), text(v, "text"), {}});
    }
    _all = std::move(now);
    tell(anew);
  }
}
void Away::tell(bool anew) {
  const std::string words = calls(_all);
  if (says && (anew || words != _said)) says(words, anew);
  _said = words;
}

double Pulse::at(Clock::time_point now) {
  if (now - _from >= each) _from = now, _up = !_up;
  const double gone = std::clamp(std::chrono::duration<double>(now - _from) / std::chrono::duration<double>(glides), 0.0, 1.0);
  const double way = std::floor(gone * pictures) / pictures;
  return _up ? way : 1 - way;
}

} // namespace terminal
