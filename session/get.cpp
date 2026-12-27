// What could be had, and having it: the list that comes with WeaverOS and the places that a person added, and an
// application fetched from its place (core/places). From there on it goes the way of `take` (apps.cpp): it is unpacked, and the
// session's dialog decides whether it runs, which says where it came from.
//
// Nobody on the network is asked before somebody here says `get`. An agent may say it of what a list names, whose addresses stand
// fast; an address of one's own is a person's to name, as one can carry words out.

#include "desk.hpp"
#include "session.hpp"
#include "small.hpp"

#include <algorithm>
#include <format>

namespace living {

using apps::size_words;

fs::path Session::own_places() const { return _options.home / "places.json"; }

places::List Session::to_be_had() const {
  places::List all = places::read(places::came_with(), false);
  const auto text = read_file(own_places());
  if (!text) return all;
  places::List own = places::read(*text, true);
  for (places::Place& p : own.all) {
    if (all.named(p.name)) all.troubles.push_back("'" + p.name + "' is passed over: WeaverOS's own list has that name already");
    else all.all.push_back(std::move(p));
  }
  for (std::string& each : own.troubles) all.troubles.push_back(std::move(each));
  return all;
}

void Session::add_place(const apps::App& a) {
  const auto known = _by_address.extract(a.name);
  if (const places::List all = to_be_had(); const places::Place* p = a.now.repo.empty() ? nullptr : all.named(a.name))
    if (p->own && places::same_repo(p->repo, a.before.repo) && !places::same_repo(p->repo, a.now.repo) && a.before.account && a.before.account == a.now.account) return follow_place(a.before.repo, a.now.repo);
  if (a.now.repo.empty() || to_be_had().named(a.name)) return;
  // After a restart what its release said is gone, and what it says of itself has to do.
  places::Place p{.name = a.name, .title = a.name, .is = apps::line_of(a.now.about, 120), .kind = a.now.boxed ? "boxed" : "native", .repo = a.now.repo, .own = true};
  if (known && places::same_repo(known.mapped().repo, p.repo)) p.title = known.mapped().title, p.is = known.mapped().is;
  // Written by hand it may have something in it that is not understood here, and is not to be lost.
  places::List own;
  if (const auto text = read_file(own_places())) own = places::read(*text, true);
  if (!own.troubles.empty()) return note("", utf8(own_places()) + " has something in it that is not understood, so " + places::shown(p.repo) + " is not added to it: " + own.troubles.front(), true);
  own.all.push_back(std::move(p));
  if (std::string why; !apps::write_lasting(own_places(), places::text_of(own.all), &why)) note("", why, true);
}

void Session::follow_place(const std::string& from, const std::string& to) {
  const auto text = read_file(own_places());
  places::List own = text ? places::read(*text, true) : places::List{};
  if (!own.troubles.empty()) return; // something in it is not understood, and is not to be lost
  for (places::Place& p : own.all)
    if (places::same_repo(p.repo, from)) p.repo = to;
  if (std::string why; !apps::write_lasting(own_places(), places::text_of(own.all), &why)) note("", why, true);
}

namespace {
/// The same account, called otherwise by now; or the same one's repository.
std::string called_otherwise(const std::string& was, const std::string& is) {
  const std::string who = was.substr(0, was.find('/')), now = is.substr(0, is.find('/'));
  return places::same_repo(who, now) ? places::shown(was) + " is called " + places::shown(is) + " now, and is the same account's" : "On GitHub " + who + " is called " + now + " now, and is the same account";
}
/// What was fetched is what was asked for, or why it is not.
std::string another_than_said(const apps::Unpacked& u, const places::Release& r) {
  if (u.name != r.name) return "What came calls itself '" + u.name + "', and its release calls it '" + r.name + "'";
  if (u.version.boxed != (r.kind == "boxed")) return u.version.boxed ? "What came is boxed, and its release says that it is native" : "Its release says that it is boxed, and what came is a NATIVE program, which could do on this PC what you can";
  if (!u.version.version.empty() && u.version.version != r.version) return "What came says that it is " + u.version.version + ", and its release says " + r.version;
  return {};
}
/// The end of each no, so that nobody has to wonder.
std::string and_nothing(std::string why) { return why += why.ends_with('.') || why.ends_with('?') ? " Nothing was changed" : ". Nothing was changed"; }
} // namespace

bool Session::get(const std::string& asked, const std::string& by, const who::Standing& as, loom::WeaveId asker, std::string* key, std::string* words) {
  const auto no = [&](std::string why) { return *words = std::move(why), false; };
  const bool by_address = asked.find_first_of("/:.") != std::string::npos;
  std::string name, repo;
  std::int64_t lists = 0; // whose it is by WeaverOS's own list
  if (by_address) {
    if (asked.size() > 4 && same_name(asked.substr(asked.size() - 4), ".zip")) return no("`take` puts in a .zip that is on this PC, and `get` fetches what the list has, by its name");
    if (repo = places::repo_of(asked, words); repo.empty()) return false;
  } else {
    name = as_written(asked);
    const places::List all = to_be_had();
    const places::Place* place = all.named(name);
    const apps::App* a = _apps.named(name);
    // Where it came from goes before what a list says now: it is that one that is wanted newer.
    if (a && a->now && !a->now.repo.empty()) repo = a->now.repo;
    else if (place) repo = place->repo, name = place->name, lists = place->account;
    else if (a || piece_named(name)) return no("nobody here knows where a newer '" + name + "' would be: it was not fetched from anywhere, and no list has it. Its maker has it, and `take <file.zip>` puts it in");
    else return no("no list has anything called '" + name + "'. `apps` shows what can be had by name, and `get https://github.com/<who>/<what>` takes it from a place that you know");
  }
  // Before anything is fetched that would only be thrown away again.
  if (const Request* r = request_named(name); r && r->question && _asker->asking(r->question)) return no("a window asks already whether '" + name + "' may run: that one is to be answered first");
  if (const loom::host::AuthorityRule* rule = _store.find(name); rule && !rule->may_run)
    return no("'" + name + "' was denied by the person of this session. To take that back: " + (RootPipe::there ? "`root`, yes to Windows, and there `lift " + name + "`" : "`lift " + name + "`") + ". Then `get " + name + "` asks anew");
  if (said_no_to(name, "", by, words)) return false;
  if (std::ranges::any_of(_taking, [&](const auto& t) { return !t->repo.empty() && places::same_repo(t->repo, repo); })) return no((name.empty() ? places::shown(repo) : "'" + name + "'") + " is being fetched already");
  if (_taking.size() >= (who::may(who::Rule::get_last_place, as) ? most_taking : most_taking - 1)) return no(std::format("{} are being put in already; ask again in a moment", _taking.size()));

  auto t = std::make_unique<Taking>();
  t->key = *key = std::format("take-{}", _next_taking++), t->by = by, t->as = as, t->zip = name.empty() ? places::shown(repo) : name, t->repo = repo, t->by_address = by_address, t->asker = asker, t->tell_at = now_ms() + 1500;
  const apps::App* a = _apps.named(name);
  // What there is now, as it is while this is asked.
  const std::int64_t account = a && a->now && places::same_repo(a->now.repo, repo) ? a->now.account : lists;
  const std::string has = a && a->now ? a->now.version : "", sum = a && a->now && _apps.there(*a, a->now) ? a->now.sum : "";
  const fs::path file = _apps.where() / std::format(".fetched-{}.zip", _next_taking);
  t->thread = std::jthread([this, name, asked_for = repo, account, has, sum, file, to = t.get(), there = places::GitHub(_options.stand_in)](std::stop_token stop) {
    const auto ends = [&](std::string why) { to->got = {.why = std::move(why)}, to->done = true; };
    std::string why, repo = asked_for, moved;
    try {
      std::optional<places::Whose> whose;
      std::optional<places::Release> r = there.newest(repo, stop, &why, &moved);
      if (std::string unsaid; !r && !moved.empty() && account && (whose = there.whose(moved, stop, &unsaid))) {
        // It is known whose it was, so whose it is now can be said: the same people's under another name are followed, and nobody else.
        if (whose->account != account) return ends(and_nothing(places::shown(repo) + " is " + places::shown(moved) + " now, and that is another account's. If you know them, `get " + places::address_of(moved) + "`"));
        to->along = called_otherwise(repo, moved), repo = moved;
        r = there.newest(repo, stop, &why);
      }
      if (!r) return ends(and_nothing(why));
      to->release = *r;
      if (!name.empty() && !same_name(r->name, name)) return ends(and_nothing(places::shown(repo) + " has '" + r->name + "' now, and '" + name + "' was asked for"));
      if (apps::newer(r->weaveros, WEAVEROS_VERSION) > 0) return ends(and_nothing(std::format("{} {} wants WeaverOS {}, and this is {}: a newer WeaverOS comes first", r->title, r->version, r->weaveros, WEAVEROS_VERSION)));
      if (!sum.empty() && r->sha256.starts_with(sum)) return to->is_newest = true, ends(std::format("You have the newest there is: {} {}", r->title, r->version));
      if (!has.empty() && apps::newer(r->version, has) < 0) return ends(and_nothing(std::format("You have {} {}, and the newest release of {} is {}, which is older", r->title, has, places::shown(repo), r->version)));
      std::string unsaid;
      if (!whose) whose = there.whose(repo, stop, &unsaid);
      to->of = r->bytes;
      std::error_code bad;
      _apps.about_to();
      fs::create_directories(file.parent_path(), bad);
      if (!there.fetch(*r, file, stop, [&](std::uint64_t came) { to->came = came; }, &why)) return ends(and_nothing(why));
      apps::Unpacked u = _apps.unpack(file, stop);
      fs::remove(file, bad);
      if (!u.why.empty()) return ends(and_nothing(std::format("{} {} cannot be put in: {}", r->title, r->version, u.why)));
      if (const std::string other = another_than_said(u, *r); !other.empty()) return _apps.leave(u), ends(other + ". Nothing of it was put in; its maker has to mend that");
      u.version.version = r->version, u.version.repo = r->repo, u.version.release = r->tag, u.version.unsaid = unsaid;
      if (whose) u.version.account = whose->account, u.version.repository = whose->repository;
      to->got = std::move(u), to->done = true;
    } catch (const std::exception& e) {
      ends(std::string("it could not be fetched: ") + e.what());
    }
  });
  _taking.push_back(std::move(t));
  return true;
}

bool Session::look_for_newer(const std::string& by, const who::Standing& as, std::string* key, std::string* words) {
  struct Has {
    std::string name, version, sum, repo;
    bool known = false; ///< whose that was
  };
  std::vector<Has> all;
  std::string by_hand, along;
  for (const apps::App& a : _apps.all()) {
    if (!a.now) continue;
    if (!a.now.repo.empty()) all.push_back({a.name, a.now.called(), a.now.sum, a.now.repo, a.now.account != 0});
    else if (const std::string tutorial = places::tutorial_sum(); !tutorial.empty() && !a.now.sum.empty() && tutorial.starts_with(a.now.sum)) along = "\n" + a.name + ": it came with WeaverOS, and a newer one comes with a newer WeaverOS";
    else by_hand += (by_hand.empty() ? "" : ", ") + a.name;
  }
  const std::string rest = along + (by_hand.empty() ? "" : "\n" + by_hand + ": put in by hand, so nobody here knows where a newer one would be");
  if (all.empty()) return *words = (rest.empty() ? "Nothing is installed yet. `apps` shows what can be had." : "Nothing you have has a newer one to look for." + rest), true; // which is an answer, and nothing went wrong
  if (_taking.size() >= (who::may(who::Rule::get_last_place, as) ? most_taking : most_taking - 1)) return *words = "something is being put in; ask again in a moment", false;
  auto t = std::make_unique<Taking>();
  t->key = *key = std::format("take-{}", _next_taking++), t->by = by, t->as = as, t->only_looks = true;
  t->thread = std::jthread([all = std::move(all), rest, to = t.get(), there = places::GitHub(_options.stand_in)](std::stop_token stop) {
    std::string out;
    int newer = 0;
    for (const Has& h : all) {
      std::string why, moved;
      const auto r = there.newest(h.repo, stop, &why, &moved);
      out += h.name + " " + h.version + ": ";
      if (!r && h.known && !moved.empty()) out += places::shown(h.repo) + " is " + places::shown(moved) + " now. `get " + h.name + "` finds out whether that is the same account";
      else if (!r) out += why;
      else if (r->sha256.starts_with(h.sum)) out += "the newest there is";
      else if (apps::newer(r->version, h.version) < 0) out += "newer than its release, which is " + r->version;
      else ++newer, out += r->version + " is there. `get " + h.name + "` puts it in";
      out += "\n";
    }
    to->got.why = (newer ? "" : "nothing newer is there\n") + out + (rest.empty() ? "" : rest.substr(1) + "\n") + "Nothing was changed", to->done = true;
  });
  _taking.push_back(std::move(t));
  return true;
}

void Session::tell_how_far(Taking& t) {
  if (t.repo.empty() || now_ms() < t.tell_at) return;
  t.tell_at = now_ms() + 10'000;
  const std::uint64_t came = t.came, of = t.of;
  tell(t.asker, msg::OnItsWay{t.zip, of == 0 ? "GitHub is asked for " + t.zip + ", and has not answered yet" : std::format("{} is on its way: {} of {}", t.zip, size_words(came), size_words(of)), std::int64_t(came), std::int64_t(of)});
}

std::string Session::is_here(const Taking& t) const {
  const places::Release& r = *t.release;
  const apps::App* a = _apps.named(r.name);
  return std::format("{} {} is here, from {}. A window asks you now whether it may run: say yes, and it {}. `approvals wait {}` hears the answer", r.title, r.version, places::shown(r.repo),
                     a && a->now ? "takes the place of " + a->now.called() + ", with all that that one kept" : "opens", r.name);
}

std::string Session::offered(std::vector<msg::Offer>* out) const {
  const places::List all = to_be_had();
  std::string words;
  std::size_t name = 0, title = 0;
  std::vector<const places::Place*> those;
  for (const places::Place& p : all.all)
    if (const apps::App* a = _apps.named(p.name); (!p.soon || !_options.stand_in.empty()) && (!a || !a->now)) those.push_back(&p), name = std::max(name, p.name.size()), title = std::max(title, p.title.size());
  for (const places::Place* p : those) {
    out->push_back({p->name, p->title, p->is, p->kind, places::address_of(p->repo), p->own});
    const auto t = std::ranges::find_if(_taking, [&](const auto& each) { return each->repo == p->repo; });
    const std::string how = t == _taking.end() ? "" : (*t)->of == 0 ? "  (being asked for)" : std::format("  (being fetched: {} of {})", size_words((*t)->came), size_words((*t)->of));
    words += std::format("  {:<{}}  {:<{}}  {}{}\n", p->name, name, p->title, title, p->is, how);
  }
  if (!those.empty()) words = "To be had, by `get <name>`; each asks you before it runs:\n" + words;
  for (const std::string& each : all.troubles) words += "  in " + utf8(own_places()) + ": " + each + "\n";
  return words;
}

std::string Session::offer_words(const std::string& name) const {
  const places::List all = to_be_had();
  const places::Place* p = all.named(name);
  if (!p) return {};
  return std::format("{}: {}{}\n  not here yet. `get {}` fetches it from {}{} and asks you before it runs", p->title, p->is, p->kind.empty() ? "" : "\n  " + std::string(p->kind == "boxed" ? "boxed: it has its window and what it keeps, and reaches nothing else of yours" : "NATIVE: a program that can do on this PC what you can"),
                     p->name, places::shown(p->repo), p->own ? ", which you added," : "");
}

void Desk::does(const msg::Get& m, loom::Mail& mail) {
  std::string key, words;
  const std::string by = _s->who(mail.sender());
  const who::Standing as = _s->standing(mail.sender());
  const bool begun = m.name.empty() ? _s->look_for_newer(by, as, &key, &words) : _s->get(m.name, by, as, mail.sender(), &key, &words);
  if (!begun) return (void)mail.answer(loom::Refused{words});
  if (key.empty()) return (void)mail.answer(loom::Result{words});
  _awaiting.emplace_back(key, mail.defer_answer());
}

} // namespace living
