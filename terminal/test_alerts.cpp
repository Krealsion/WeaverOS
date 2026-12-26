// Whose alerts are shown, what their button says, and that its pulse wakes nothing.
#include "alerts.hpp"

#include <mail.hpp>
#include <zengine/rehearsal.hpp>

#include <set>

using namespace terminal;
using namespace std::chrono_literals;

namespace {
std::string names(const std::string& option, const std::string& prose_to) {
  std::string out;
  for (const std::string& n : who_may_call(option, prose_to)) out += n + ";";
  return out;
}

namespace mail = living::mail;
/// A terminal that is put away, and what its sign says: "+" before the words where it is something new.
struct PutAway {
  Away away;
  std::vector<std::string> said;
  PutAway() {
    away.says = [this](const std::string& words, bool anew) { said.push_back((anew ? "+" : "") + words); };
    away.now(nullptr, "Joshua", {"vision", "ada"}, {});
  }
  std::string last() const { return said.empty() ? "nothing" : said.back(); }
  void came(std::int64_t n, const char* from, const char* as_role = "living.mail") {
    loom::Value v(loom::schema_of<mail::AlertCame>());
    v.set("n", loom::Cell::integer(n)).set("from", loom::Cell::text(from)).set("text", loom::Cell::text("now"));
    away.came({Arrival::Kind::Word, 0, std::move(v), "", 0, as_role});
  }
  void seen(std::int64_t n, const char* by) {
    loom::Value v(loom::schema_of<mail::AlertSeen>());
    v.set("n", loom::Cell::integer(n)).set("by", loom::Cell::text(by)).set("at", loom::Cell::text("09:00"));
    away.came({Arrival::Kind::Word, 0, std::move(v), "", 0, "living.mail"});
  }
  void answer(const std::vector<mail::Alert>& all) {
    loom::Cell::Array rows;
    for (const mail::Alert& a : all) {
      loom::Value v(loom::schema_of<mail::Alert>());
      v.set("n", loom::Cell::integer(a.n)).set("from", loom::Cell::text(a.from)).set("to", loom::Cell::text(a.to)).set("about", loom::Cell::text(a.about)).set("text", loom::Cell::text(a.text)).set("at", loom::Cell::text(a.at)).set("seen", loom::Cell::text(a.seen));
      rows.push_back(loom::Cell::message(std::move(v)));
    }
    loom::Value v(loom::schema_of<mail::Alerts>());
    v.set("tag", loom::Cell::integer(0)).set("all", loom::Cell::list(std::move(rows))).set("words", loom::Cell::text(""));
    away.came({Arrival::Kind::Answer, 7, std::move(v), "", 0, ""});
  }
};
} // namespace

ZEN_TEST("whose alerts are shown is the person's to say, and to begin with it is whoever plain words go to") {
  ZEN_CHECK_SAME(names("", "Vision"), "vision;");
  ZEN_CHECK_SAME(names("", ""), "");
  ZEN_CHECK_SAME(names("ada, Grace", "vision"), "ada;grace;");
  ZEN_CHECK_SAME(names(" ada ,, grace linus", "vision"), "ada;grace;linus;");
  ZEN_CHECK_SAME(names("nobody", "vision"), "");
  ZEN_CHECK_SAME(names("Nobody", "vision"), "");
}

ZEN_TEST("the button says how many there are, and each name once") {
  ZEN_CHECK_SAME(calls({}), "");
  ZEN_CHECK_SAME(calls({{1, "vision", "a"}}), "1 alert \xc2\xb7 vision");
  ZEN_CHECK_SAME(calls({{1, "vision", "a"}, {2, "Vision", "b"}, {3, "ada", "c"}}), "3 alerts \xc2\xb7 vision, ada");
  ZEN_CHECK_SAME(calls({{1, "a", ""}, {2, "b", ""}, {3, "c", ""}, {4, "d", ""}}), "4 alerts \xc2\xb7 a, b and 2 more");
}

ZEN_TEST("somebody else's words are one row, with nothing in it that is not seen, and not without end") {
  ZEN_CHECK_SAME(call_in_a_row("Please don't push yet.\n\n  The gate   is red.\n"), "Please don't push yet. The gate is red.");
  ZEN_CHECK_SAME(call_in_a_row("a\x1b[31m\xe2\x80\xae" "b"), "a\xe2\x90\x9b[31m<202E>b");
  ZEN_CHECK_SAME(call_in_a_row(std::string(300, 'x')), std::string(200, 'x') + "\xe2\x80\xa6");
  std::string wide;
  for (int i = 0; i < 201; ++i) wide += "\xc3\xa9";
  ZEN_CHECK_SAME(call_in_a_row(wide).size(), std::size_t(200 * 2 + 3)); // counted by letters, and none is cut in two
  ZEN_CHECK_SAME(call_in_a_row("short", 5), "short");
}

ZEN_TEST("the pulse is a few pictures in some seconds, and goes from the one red to the other and back") {
  Pulse p;
  Pulse::Clock::time_point now{1h};
  p.begin(now);
  ZEN_CHECK_SAME(p.at(now), 1.0);
  // At full pace, for a minute.
  int pictures = 0;
  double was = 1, low = 1, high = 0;
  for (int i = 0; i < 3600; ++i) {
    const double is = p.at(now += 16667us);
    pictures += is != was, was = is, low = std::min(low, is), high = std::max(high, is);
  }
  ZEN_CHECK(low == 0 && high == 1);
  ZEN_CHECK(pictures <= 60 * 2 + 5);
  // At rest: some steps every three seconds, and none between them. Each time it comes to its end within these.
  std::set<double> ends;
  for (int beat = 0; beat < 10; ++beat) {
    now += 2500ms;
    double is = 0;
    for (int i = 0; i < 30; ++i) is = p.at(now += 16667us);
    ends.insert(is);
  }
  ZEN_CHECK(ends == (std::set<double>{0, 1}));
}

ZEN_TEST("while the terminal is put away its sign says who calls, once for each, until that was seen") {
  PutAway p;
  p.came(1, "grace");
  ZEN_CHECK_SAME(p.last(), "nothing"); // whose are shown is the person's to say, here too
  p.came(2, "Vision", "check.faulty");
  ZEN_CHECK_SAME(p.last(), "nothing"); // it was not the session's mail that said so
  p.came(2, "Vision");
  ZEN_CHECK_SAME(p.last(), "+1 alert \xc2\xb7 Vision");
  const std::size_t before = p.said.size();
  p.came(2, "Vision");
  ZEN_CHECK_SAME(p.said.size(), before);
  p.came(3, "ada");
  ZEN_CHECK_SAME(p.last(), "+2 alerts \xc2\xb7 Vision, ada");
  p.seen(3, "grace"); // of one that this person sent her
  ZEN_CHECK_SAME(p.last(), "+2 alerts \xc2\xb7 Vision, ada");
  p.seen(2, "joshua"); // at another terminal
  ZEN_CHECK_SAME(p.last(), "1 alert \xc2\xb7 ada");
  p.away.now(nullptr, "Joshua", {"vision", "ada"}, {});
  ZEN_CHECK_SAME(p.last(), "");
}

ZEN_TEST("a session that began anew says which there are: what is known already is no news") {
  PutAway p;
  p.came(2, "vision");
  const std::size_t before = p.said.size();
  p.answer({{1, "vision", "joshua", "", "old", "", "09:00"}, {2, "vision", "joshua", "", "now", "", ""}, {4, "joshua", "vision", "", "mine", "", ""}, {5, "vision", "grace", "", "hers", "", ""}, {6, "grace", "joshua", "", "not wanted", "", ""}});
  ZEN_CHECK_SAME(p.said.size(), before);
  p.answer({{2, "vision", "joshua", "", "now", "", ""}, {7, "vision", "joshua", "", "meanwhile", "", ""}});
  ZEN_CHECK_SAME(p.last(), "+2 alerts \xc2\xb7 vision");
  p.answer({{7, "vision", "joshua", "", "meanwhile", "", ""}});
  ZEN_CHECK_SAME(p.last(), "1 alert \xc2\xb7 vision");
}
