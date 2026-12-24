// The session's letters on disk: every letter kept in one file, written whole after each post
// through a file beside it, so a letter is either kept or not, never half.
#include "mail.hpp"

#include <replace.hpp>
#include <small.hpp>
#include <zengine/kept.hpp>

#include <algorithm>
#include <chrono>
#include <format>
#include <fstream>
#include <iterator>
#include <thread>

namespace fs = std::filesystem;

namespace living::mail {

std::string with_names(const std::string& to, const std::function<std::string(const std::string&)>& written) {
  std::string out;
  for (std::size_t i = 0; i < to.size();) {
    const std::size_t end = std::min(to.find_first_of(", ", i), to.size());
    if (end > i) out += written(to.substr(i, end - i));
    if (end < to.size()) out += to[end];
    i = end + 1;
  }
  return out;
}

std::vector<std::string> names_in(const std::string& to) {
  std::vector<std::string> out;
  (void)with_names(to, [&](const std::string& name) { return out.emplace_back(name); });
  return out;
}

namespace {
std::string text_of(const zen::Kept& row, const char* name) {
  const zen::Kept* v = row.find(name);
  return v && v->as_text() ? *v->as_text() : std::string();
}
} // namespace

bool for_reader(const Letter& l, const std::string& reader) {
  if (same_name(l.from, reader)) return true;
  return std::ranges::any_of(names_in(l.to), [&](const std::string& n) { return same_name(n, reader) || same_name(n, "all"); });
}

PostOffice::PostOffice(fs::path folder) : _folder(std::move(folder)) { (void)ready(); }

bool PostOffice::ready() {
  if (_ready) return true;
  const fs::path file = _folder / "letters.json";
  std::error_code bad;
  if (!fs::exists(file, bad)) return _ready = true;
  // Another program may hold it for a moment. While it cannot be read nothing is kept, so that no new
  // letter takes the place of the old ones.
  std::string bytes;
  bool read = false;
  for (int tries = 0; !read && tries < 10; ++tries) {
    if (tries) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    std::ifstream in(file, std::ios::binary);
    bytes.assign(std::istreambuf_iterator<char>(in), {});
    read = in.is_open() && !in.bad();
  }
  if (!read) return _trouble = "the letters in " + file.string() + " cannot be read now, so none is kept or handed over", false;
  const auto kept = zen::Kept::from_text(bytes);
  if (!kept || !kept->map()) {
    fs::path aside;
    for (int n = 1; aside.empty() || fs::exists(aside, bad); ++n) aside = _folder / std::format("letters.json.unread-{}", n);
    fs::rename(file, aside, bad);
    if (bad) return _trouble = "the letters in " + file.string() + " are not what was written, and cannot be moved aside: " + bad.message(), false;
    _trouble = "the letters could not be read, so the mail begins anew; what was there is in " + aside.string();
    return _ready = true;
  }
  _trouble.clear();
  if (const zen::Kept* last = kept->find("last"))
    if (auto n = last->as_whole()) _last = *n;
  if (const zen::Kept* cs = kept->find("cursors"); cs && cs->map()) {
    for (const auto& [name, n] : *cs->map())
      if (auto w = n.as_whole()) _cursors.emplace_back(name, *w);
  }
  if (const zen::Kept* rows = kept->find("letters"); rows && rows->list()) {
    for (const zen::Kept& row : *rows->list()) {
      Letter l;
      if (const zen::Kept* n = row.find("n"))
        if (auto w = n->as_whole()) l.n = *w;
      l.from = text_of(row, "from"), l.to = text_of(row, "to"), l.about = text_of(row, "about");
      l.text = text_of(row, "text"), l.at = text_of(row, "at");
      if (l.n > _last) _last = l.n;
      _letters.push_back(std::move(l));
    }
  }
  return _ready = true;
}

std::int64_t PostOffice::post(const std::string& from, const Post& p, const std::string& at,
                              std::string* words) {
  if (!ready()) return *words = _trouble, 0;
  if (names_in(p.to).empty()) return *words = "a letter wants someone to go to (to=, or all)", 0;
  if (p.text.empty()) return *words = "a letter wants words", 0;
  if (p.text.size() > kLongest)
    return *words = "a letter is at most " + std::to_string(kLongest) + " bytes", 0;
  if (p.to.size() > kAround || p.about.size() > kAround)
    return *words = "whom a letter goes to, and what it is about, are at most " + std::to_string(kAround) + " bytes each", 0;
  const Letter l{_last + 1, from, p.to, p.about, p.text, at};
  const std::vector<Letter> before = _letters;
  _letters.push_back(l);
  if (_letters.size() > kKept) _letters.erase(_letters.begin());
  ++_last;
  if (!write(words)) {
    _letters = before; // the oldest too, which had to go for it
    --_last;
    return 0;
  }
  return l.n;
}

std::int64_t PostOffice::at(const std::string& name) const {
  const auto found = std::ranges::find(_cursors, name, &std::pair<std::string, std::int64_t>::first);
  return found == _cursors.end() ? 0 : found->second;
}

std::int64_t PostOffice::cursor(const std::string& reader) const {
  if (const std::int64_t n = at(reader)) return n;
  std::int64_t most = 0;
  for (const auto& [name, n] : _cursors)
    if (same_name(name, reader)) most = std::max(most, n);
  return most;
}

bool PostOffice::taken(const Letter& l, const std::string& reader) const {
  if (l.n > cursor(reader)) return false;
  // Each spelling was a name of its own once: a cursor went past letters to another one, and nobody was handed them. So
  // one counts as handed over by the cursor of the name that stands in it; `take` writes that as its reader has it.
  bool named = false;
  for (const std::string& n : names_in(l.to)) {
    if (same_name(n, "all")) return true;
    if (!same_name(n, reader)) continue;
    if (at(n) >= l.n) return true;
    named = true;
  }
  return !named || same_name(l.from, reader);
}

Letters PostOffice::take(const std::string& reader, const Take& t) {
  if (!ready()) return {t.tag, t.since < 0 ? 0 : t.since, {}, _trouble};
  Letters out = looked(reader, t);
  if (t.since >= 0) return out;
  bool changed = out.next != at(reader);
  for (Letter& l : out.letters) {
    const std::string to = with_names(l.to, [&](const std::string& n) { return same_name(n, reader) ? reader : n; });
    if (to == l.to) continue;
    l.to = std::ranges::find(_letters, l.n, &Letter::n)->to = to;
    changed = true;
  }
  if (!changed) return out;
  if (const auto mine = std::ranges::find(_cursors, reader, &std::pair<std::string, std::int64_t>::first); mine != _cursors.end()) mine->second = out.next;
  else _cursors.emplace_back(reader, out.next);
  std::string words;
  if (!write(&words)) out.words = words;
  return out;
}

const Letter* PostOffice::letter(std::int64_t n) const {
  const auto found = std::ranges::find(_letters, n, &Letter::n);
  return found == _letters.end() ? nullptr : &*found;
}

Letters PostOffice::unread(const std::string& reader, std::int64_t tag) const {
  Letters out = looked(reader, Take{-1, "", tag});
  std::erase_if(out.letters, [&](const Letter& l) { return same_name(l.from, reader); }); // it knows what it wrote
  // What it wrote that someone it named has not read yet: past the cursor of the name as it stands there.
  std::vector<std::string> waiting;
  for (const Letter& l : _letters) {
    if (!same_name(l.from, reader)) continue;
    std::string who;
    for (const std::string& n : names_in(l.to))
      if (!same_name(n, "all") && !same_name(n, reader) && at(n) < l.n) who += (who.empty() ? "" : ", ") + n;
    if (!who.empty()) waiting.push_back(std::format("#{} by {}", l.n, who));
  }
  constexpr std::size_t said = 10; // the newest; the rest counted
  if (!waiting.empty()) {
    out.words = "sent, not read yet: ";
    if (waiting.size() > said)
      out.words += std::format("{} older, then ", waiting.size() - said),
          waiting.erase(waiting.begin(), waiting.end() - said);
    for (std::size_t i = 0; i < waiting.size(); ++i) out.words += (i ? "; " : "") + waiting[i];
  }
  out.next = cursor(reader);
  return out;
}

Letters PostOffice::looked(const std::string& reader, const Take& t) const {
  Letters out;
  out.tag = t.tag;
  out.next = t.since < 0 ? cursor(reader) : t.since;
  for (const Letter& l : _letters) {
    if (t.since < 0 ? taken(l, reader) : l.n <= t.since) continue;
    if (t.about.empty() ? !for_reader(l, reader) : !same_name(l.about, t.about)) continue;
    if (out.letters.size() == kTaken) {
      out.words = "more after these: ask again from next";
      break;
    }
    out.letters.push_back(l);
    out.next = std::max(out.next, l.n);
  }
  // Nothing more for this reader: next is the newest number, so a reader asking again hears only
  // what is newer than now.
  if (out.words.empty()) out.next = std::max(out.next, _last);
  return out;
}

bool PostOffice::write(std::string* words) const {
  std::error_code e;
  fs::create_directories(_folder, e);
  zen::Kept all(zen::Kept::Map{});
  all["last"] = _last;
  zen::Kept cursors(zen::Kept::Map{});
  for (const auto& [name, n] : _cursors) cursors[name] = n;
  all["cursors"] = std::move(cursors);
  zen::Kept::List rows;
  for (const Letter& l : _letters) {
    zen::Kept row(zen::Kept::Map{});
    row["n"] = l.n, row["from"] = l.from, row["to"] = l.to, row["about"] = l.about;
    row["text"] = l.text, row["at"] = l.at;
    rows.push_back(std::move(row));
  }
  all["letters"] = zen::Kept(std::move(rows));
  const fs::path next = _folder / "letters.json.next";
  {
    std::ofstream out(next, std::ios::binary | std::ios::trunc);
    out << all.to_text();
    if (!out.flush()) return *words = "the mail could not be written to " + next.string(), false; // a full disk says so here
  }
  if (!replaced([&] { return fs::rename(next, _folder / "letters.json", e), !e; }))
    return *words = "the mail could not be kept: " + e.message(), false;
  return true;
}

} // namespace living::mail
