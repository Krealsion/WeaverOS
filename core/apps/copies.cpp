#include "copies.hpp"

#include <held.hpp>
#include <small.hpp>

#include <zengine/kept.hpp>

#include <algorithm>
#include <chrono>
#include <format>

namespace living::apps {

using zen::Kept;

namespace {
constexpr std::uintmax_t most_together = 200ull << 20;
constexpr std::int64_t hour = 3600, day = 24 * hour;

std::int64_t seconds_now() { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }

std::string text_at(const Kept& row, const char* name) {
  const Kept* v = row.find(name);
  return v && v->as_text() ? *v->as_text() : std::string{};
}
std::optional<Kept> row_in(const fs::path& file) {
  const auto text = read_file(file);
  auto row = text ? Kept::from_text(*text) : std::nullopt;
  return row && row->map() ? std::move(row) : std::nullopt;
}
} // namespace

Copies::Copies(fs::path home, std::string name, std::function<void()> step) : _home(std::move(home)), _where(_home / "copies" / Held::file_name(name)), _name(std::move(name)), _step(std::move(step)) {}

std::optional<Copies::Now> Copies::now() const {
  const auto row = row_in(_where / "now.json");
  if (!row) return {};
  const Kept* since = row->find("since");
  return Now{{text_at(*row, "build"), text_at(*row, "called")}, text_at(*row, "lacks"), since ? since->as_whole().value_or(0) : 0, text_at(*row, "unkept"), text_at(*row, "set_since")};
}

bool Copies::now_is(const Now& now, std::string* why) const {
  if (const auto is = this->now(); is && is->is.id == now.is.id && is->is.called == now.is.called && is->lacks == now.lacks && is->unkept == now.unkept && is->set_since == now.set_since) return true;
  Kept row(Kept::Map{});
  row["build"] = now.is.id, row["called"] = now.is.called;
  if (!now.lacks.empty()) row["lacks"] = now.lacks, row["since"] = now.since;
  if (!now.unkept.empty()) row["unkept"] = now.unkept;
  if (!now.set_since.empty()) row["set_since"] = now.set_since;
  std::error_code bad;
  fs::create_directories(_where, bad);
  return write_lasting(_where / "now.json", row.to_text(), why);
}

bool Copies::taken_by(const Build& is, std::string* why, const std::string& set_as_in) const {
  Now to{.is = is};
  if (const auto was = now()) to.set_since = was->set_since;
  if (!set_as_in.empty()) {
    const auto row = row_in(_where / set_as_in / "copy.json");
    to.set_since = row ? text_at(*row, "set_since") : "";
  }
  return now_is(to, why);
}

std::vector<Copy> Copies::all() const {
  std::vector<Copy> out;
  std::error_code none;
  for (const auto& each : fs::directory_iterator(_where, none)) {
    const std::string name = utf8(each.path().filename());
    if (name.ends_with(".part") || !each.is_directory(none)) continue;
    const auto row = row_in(each.path() / "copy.json");
    if (!row) continue; // none of ours: it is left alone
    const Kept *when = row->find("when"), *bytes = row->find("bytes"), *missed = row->find("missed");
    out.push_back({name, {text_at(*row, "build"), text_at(*row, "called")}, text_at(*row, "at"), text_at(*row, "why"), when ? when->as_whole().value_or(0) : 0,
                   std::uintmax_t(bytes ? std::max<std::int64_t>(0, bytes->as_whole().value_or(0)) : 0), missed && missed->as_bool().value_or(false), text_at(*row, "set_since")});
  }
  std::ranges::sort(out, [](const Copy& a, const Copy& b) { return a.name > b.name; });
  return out;
}

bool same_text_in(const std::string& a, const std::string& b) {
  const std::size_t x = a.find('+'), y = b.find('+');
  return x != std::string::npos && y != std::string::npos && std::string_view(a).substr(x) == std::string_view(b).substr(y);
}

std::optional<Copy> Copies::newest_of(const std::string& build, bool any_player) const {
  if (build.empty()) return {};
  std::vector<Copy> row = all();
  if (const auto it = std::ranges::find(row, build, [](const Copy& each) { return each.of.id; }); it != row.end()) return std::move(*it);
  if (const auto it = std::ranges::find_if(row, [&](const Copy& each) { return any_player && same_text_in(each.of.id, build); }); it != row.end()) return std::move(*it);
  return {};
}

std::string Copies::state_in(const Copy& copy) const { return read_file(in(copy.name) / "held" / (Held::file_name(_name) + ".held")).value_or(""); }

bool Copies::say(const fs::path& to, const Copy& copy) const {
  Kept row(Kept::Map{});
  row["build"] = copy.of.id, row["called"] = copy.of.called, row["at"] = copy.at, row["when"] = copy.when, row["why"] = copy.why, row["bytes"] = std::int64_t(copy.bytes);
  if (copy.missed) row["missed"] = true;
  if (!copy.set_since.empty()) row["set_since"] = copy.set_since;
  std::string ignored;
  return write_lasting(to / "copy.json", row.to_text(), &ignored);
}

bool Copies::make(const Build& of, const std::string& for_what, std::optional<Copy>* made, bool* is_new, std::string* why) const {
  made->reset(), *is_new = false;
  const Keeps keeps(_home, _name);
  if (keeps.nothing()) return true;
  const std::vector<Copy> row = all();
  if (!row.empty() && row.front().of.id == of.id && keeps.same_as(in(row.front().name))) return *made = row.front(), true;
  Copy copy{.of = of, .at = local_time(), .why = for_what, .when = seconds_now(), .bytes = keeps.size()};
  if (const auto is = now()) copy.set_since = is->set_since;
  // By when it was made, and never one that is there; nor one before the last, whatever the clock was set to.
  const std::string stamp = std::format("{:%Y%m%d-%H%M%SZ}", std::chrono::sys_seconds(std::chrono::seconds(copy.when)));
  std::error_code bad;
  copy.name = stamp;
  for (int n = 2; fs::exists(_where / copy.name, bad); ++n) copy.name = std::format("{}-{:03}", stamp, n);
  if (!row.empty() && copy.name < row.front().name) {
    const std::string last = row.front().name.substr(0, stamp.size());
    for (int n = 2; copy.name <= row.front().name || fs::exists(_where / copy.name, bad); ++n) copy.name = std::format("{}-{:03}", last, n);
  }
  fs::path part = _where / copy.name;
  part += ".part";
  fs::remove_all(part, bad), fs::create_directories(part, bad);
  if (_step) _step();
  const bool ok = keeps.copy_to(part / "kept", why) && (say(part, copy) || (*why = utf8(part) + " could not be written", false)) && moved_whole(part, _where / copy.name, why);
  if (!ok) return fs::remove_all(part, bad), false;
  *made = std::move(copy), *is_new = true;
  return true;
}

void Copies::missed(const Copy& copy, bool is) const {
  Copy now = copy;
  now.missed = is;
  (void)say(_where / copy.name, now);
}

void Copies::take_away(const Copy& copy) const {
  std::error_code ignored;
  fs::remove_all(_where / copy.name, ignored);
}

void Copies::thin(const std::set<std::string>& here, std::int64_t now) const {
  std::error_code none;
  std::vector<fs::path> cut_short;
  for (const auto& each : fs::directory_iterator(_where, none))
    if (utf8(each.path().filename()).ends_with(".part")) cut_short.push_back(each.path());
  for (const fs::path& each : cut_short) fs::remove_all(each, none);
  for (const Copy& each : too_many(all(), here, now ? now : seconds_now())) take_away(each);
}

bool Copies::put_back(const std::string& copy, std::string* why, bool settings) const { return Keeps(_home, _name).put_back(in(copy), _step ? _step : [] {}, why, settings); }

bool Copies::unset(std::string* why) const { return Keeps(_home, _name).unset(why); }

bool Copies::remove(std::string* why) const {
  std::error_code bad;
  if (fs::remove_all(_where, bad); bad) return *why = utf8(_where) + " could not be deleted: " + bad.message(), false;
  return true;
}

bool Copies::any() const {
  std::error_code none;
  return fs::exists(_where, none);
}

std::vector<Copy> too_many(const std::vector<Copy>& row, const std::set<std::string>& here, std::int64_t now) {
  std::vector<bool> stays(row.size()), last(row.size());
  std::set<std::string> seen;
  std::size_t missed = 0;
  for (std::size_t i = 0; i < row.size(); ++i) {
    last[i] = i < 2 || (here.contains(row[i].of.id) && !seen.contains(row[i].of.id));
    seen.insert(row[i].of.id);
    stays[i] = i < 5 || last[i] || (row[i].missed && ++missed <= 10);
  }
  // From the oldest on, so that it is the first of its hour, and of its day.
  std::set<std::int64_t> hours, days;
  for (std::size_t i = row.size(); i-- > 0;) {
    const std::int64_t age = now - row[i].when;
    if (age < day && hours.insert(row[i].when / hour).second) stays[i] = true;
    if (age < 30 * day && days.insert(row[i].when / day).second) stays[i] = true;
  }
  std::uintmax_t together = 0;
  for (std::size_t i = 0; i < row.size(); ++i)
    if (stays[i]) together += row[i].bytes;
  for (std::size_t i = row.size(); i-- > 0 && together > most_together;)
    if (stays[i] && !last[i]) stays[i] = false, together -= row[i].bytes;
  std::vector<Copy> out;
  for (std::size_t i = 0; i < row.size(); ++i)
    if (!stays[i]) out.push_back(row[i]);
  return out;
}

} // namespace living::apps
