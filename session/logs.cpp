// The session's logs, at `living.log` (core/log says the shapes and who may read which).

#include "participants.hpp"
#include "session.hpp"
#include "small.hpp"

#include <algorithm>
#include <format>

namespace living {

namespace {
template <class T>
void respond(loom::Mail& mail, const std::string& kind, const T& t) {
  if (kind == "guests") (void)mail.answer(t);
  else (void)mail.reply(t);
}
} // namespace

log::Book* Session::log_for(loom::WeaveId sender, const std::string& of, bool write, std::string* kind, std::string* by, std::string* words) {
  std::string writer;
  if (!space_of(sender, kind, by, &writer)) return *words = "the logs are for this session's guests, pieces and weaves, and do not know who you are", nullptr;
  if (of.empty()) return _log.get();
  // Who reads a person's log is in the guests file, and may have been written there since.
  read_guests(true);
  const auto named_by = [&](const Guest& person) { return std::ranges::any_of(person.readers, [&](const std::string& each) { return same_name(each, *by); }); };
  if (of == "root" && !write && *kind == "guests") {
    const auto me = _guests.find(*by);
    const bool reads = (me != _guests.end() && me->second.person) || std::ranges::any_of(_guests, [&](const auto& p) { return p.second.person && named_by(p.second); });
    if (reads) return &root_log();
  }
  const auto g = guest_named(of);
  if (g != _guests.end() && g->second.person && *kind == "guests" && (g->first == *by || (!write && named_by(g->second)))) {
    auto& book = _own_logs[g->first];
    if (!book) {
      std::error_code bad;
      fs::create_directories(_options.home / "private", bad);
      book = std::make_unique<log::Book>(_options.home / "private" / (g->first + ".log"));
    }
    return book.get();
  }
  // Said alike of a log one may not read and of a name that is nobody's.
  return *words = "there is no log of '" + of + "' for you here", nullptr;
}

void Logs::on(const log::Look& m, loom::Mail& mail) {
  std::string kind, by, words;
  const log::Book* book = _s->log_for(mail.sender(), m.of, false, &kind, &by, &words);
  respond(mail, kind, book ? book->look(m) : log::Entries{.of = m.of, .tag = m.tag, .words = words});
}

void Logs::on(const log::Show& m, loom::Mail& mail) {
  std::string kind, by, words;
  const log::Book* book = _s->log_for(mail.sender(), m.of, false, &kind, &by, &words);
  log::Entries out{.of = m.of, .tag = m.tag, .words = words};
  if (book) {
    if (auto e = book->entry(m.n)) out.ok = true, out.next = m.n, out.entries.push_back(std::move(*e));
    else out.words = std::format("there is no entry {} in it", m.n);
  }
  respond(mail, kind, out);
}

void Logs::on(const log::Write& m, loom::Mail& mail) {
  std::string kind, by, words;
  log::Book* book = _s->log_for(mail.sender(), m.of, true, &kind, &by, &words);
  log::Entries out{.of = m.of, .tag = m.tag, .words = words};
  if (book && m.words.find_first_not_of(" \t\r\n") == std::string::npos) out.words = "there are no words in it";
  else if (book && m.words.size() > log::Book::kLongest) out.words = std::format("what is written into a log is at most {} bytes", log::Book::kLongest);
  else if (book) {
    const std::int64_t n = book->write(local_time(), by, log::as_said(m.words), false);
    if (n > 0) out.ok = true, out.next = n, out.entries.push_back(*book->entry(n));
    else out.words = "it could not be written down";
  }
  respond(mail, kind, out);
}

} // namespace living
