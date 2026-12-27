// The first look of a question: a few plain lines for somebody who typed `get field` because it is fun, and wants to know
// what it is, who it is from, what it can do to them, and yes or no. The rest of what is known stands under "More about it"
// (approvals.cpp, ask_person), with the choices that are for who builds.
//
// It is for what a friend meets in the first hour: an application from a list or a .zip, a newer version of one, and a newer
// WeaverOS that they put in themselves. Whatever else is asked has no first look, and is shown whole.
//
// Three things hold for every line of it:
// - It is true by itself. Nobody has to read more to be told what may harm them, so each warning stands here too.
// - What the maker of a thing wrote stands in quotation marks, and is said to be the maker's. A title is given without
//   that for WeaverOS's own list alone.
// - Its no does what it says. Who was asked because they asked themselves says no for now. What somebody else asked for stays
//   out, as with the no under "More about it".

#include "session.hpp"
#include "small.hpp"

#include <line_words.hpp>

#include <algorithm>
#include <format>

namespace living {

namespace {
/// Somebody else's words, which end where their quotation marks do.
std::string quoted(const std::string& words, std::size_t most) {
  std::string out;
  for (const char c : terminal::harmless(apps::line_of(words, most))) out += c == '"' ? '\'' : c;
  return "\"" + out + "\"";
}
void say(std::string* all, const std::string& paragraph) { *all += (all->empty() ? "" : "\n\n") + paragraph; }

constexpr const char* reaches_nothing = "It has a window of its own and remembers what you do in it. It cannot see your files, use the internet or start other programs.";
constexpr const char* does_anything = "This one is a program. It can do everything on this PC that you can: read and delete your files, use the internet, start other programs. Say yes only if you know who made it, and trust them.";
} // namespace

namespace {
/// Whether that is the page which WeaverOS's own list means: at its address, and from the account that the list has for it, whatever that is called now.
/// Where it could not be found out whose page it is, the address has to do, and that is said.
bool its_page(const places::Place& p, const apps::Version& v) {
  if (!p.account || !v.account) return places::same_repo(p.repo, v.repo);
  const auto what = [](const std::string& repo) { return repo.substr(repo.find('/') + 1); };
  return p.account == v.account && places::same_repo(what(p.repo), what(v.repo));
}
/// The same page, though it may be called otherwise by now.
bool same_page(const apps::Version& a, const apps::Version& b) {
  return places::same_repo(a.repo, b.repo) || (a.repository != 0 && a.repository == b.repository && a.account == b.account);
}
} // namespace

bool Session::from_the_same_hands(const apps::App& a) {
  if (a.next.repo.empty() || a.now.repo.empty()) return a.next.repo.empty() && a.now.repo.empty();
  return same_page(a.now, a.next) && a.now.account != 0 && a.now.account == a.next.account;
}

std::string Session::hands_not_known(const apps::App& a) {
  if (!a.now || a.next.repo.empty() || a.next.n == a.before.n || !same_page(a.now, a.next) || (a.now.account && a.next.account)) return {};
  if (!a.next.account) return "WeaverOS could not find out whose page that is now. " + a.next.unsaid + ". So it cannot say whether it is the same people's still.";
  return "Whose page that was when you got the one you have was not written down, so WeaverOS cannot say whether it is the same people's still. You are asked this once.";
}

std::vector<Session::Careful> Session::careful_of(const std::string& name) const {
  std::vector<Careful> out;
  const apps::App& a = *_apps.named(name);
  if (a.now && same_page(a.now, a.next) && a.next.n != a.before.n && a.now.account && a.next.account && a.now.account != a.next.account)
    out.push_back({"THE SAME ADDRESS IS IN THE HANDS OF ANOTHER ACCOUNT NOW than when the one there is came from it, and it is given all that that one kept",
                   "It is at the same address as the one you have, and that address is somebody else's now: another account on GitHub has it. It is given all that the one you have remembers."});
  if (a.now && !same_page(a.now, a.next))
    out.push_back({"IT COMES FROM ELSEWHERE THAN THE ONE THERE IS, which is from " + origin(a.now) + ", and it is given all that that one kept",
                   "It is from another place than the one you have, which came from " + (a.now.repo.empty() ? origin(a.now) : places::shown(a.now.repo)) + ". It is given all that that one remembers."});
  const places::List all = to_be_had();
  if (const places::Place* p = all.named(a.name); p && !p->own && !its_page(*p, a.next) && places::same_repo(p->repo, a.next.repo))
    out.push_back({"ITS ADDRESS, WHICH WEAVEROS'S OWN LIST HAS, IS IN THE HANDS OF ANOTHER ACCOUNT NOW: this is not the '" + p->name + "' that the list means",
                   "Its address is on WeaverOS's own list, and is somebody else's now: another account on GitHub has it."});
  else if (p && !p->own && !its_page(*p, a.next))
    out.push_back({"It is NOT the '" + p->name + "' that WeaverOS's own list has, which is at " + places::shown(p->repo),
                   "It is not the '" + p->name + "' of WeaverOS's own list. That one is at " + places::shown(p->repo) + "."});
  if (a.now) return out;
  // Another by nearly the same name is a word to somebody who reads quickly, whoever chose it.
  for (const places::Place& p : all.all)
    if (const apps::App* had = _apps.named(p.name); !p.own && !(had && had->now) && places::alike(p.name, a.name))
      out.push_back({"Its name is nearly that of ANOTHER one, '" + p.name + "', which WeaverOS's own list has at " + places::shown(p.repo),
                     "Its name is nearly '" + p.name + "', and it is another. WeaverOS's own list has that one, at " + places::shown(p.repo) + "."});
  for (const apps::App& other : _apps.all())
    if (other.now && places::alike(other.name, a.name))
      out.push_back({"Its name is nearly that of ANOTHER one that you have, '" + other.name + "', from " + origin(other.now),
                     "Its name is nearly '" + other.name + "', which you have, and it is another."});
  return out;
}

FirstLook Session::first_look(const Request& r) const {
  FirstLook out;
  const bool theirs = is_person(r.owner);
  if (r.kind == Request::Kind::Core) {
    if (!theirs) return {}; // an agent's is about the work it does, and is shown whole
    out.bold = "Put the new WeaverOS in the place of this one?";
    out.plain = "Your windows close for a moment and come back, with what they kept.\n\n"
                "This is WeaverOS itself. It can do everything on this PC that you can, and it decides what else may run. Say yes only if you put in a newer one just now, or changed it yourself.";
    out.yes = "Yes, change to the new one", out.no = "No, stay with this one\nYou are asked again when you type `update`";
    out.warns = out.for_now = true;
    return out;
  }
  if (r.trusts) return look_of_trust(r);
  if (!is_next(r.name, path_of(r.file))) return {};
  const apps::App& a = *_apps.named(r.name);
  const places::List all = to_be_had();
  const places::Place* const listed = all.named(a.name);
  const bool of_the_list = listed && !listed->own && its_page(*listed, a.next), back = a.now && a.next.n == a.before.n, older = a.now && !back && apps::newer(a.next.version, a.now.version) < 0;
  // By its bytes, and not by what it is called: Loom names a file by the first half of its sum.
  const std::string tutorial = places::tutorial_sum();
  const bool is_tutorial = !tutorial.empty() && !a.next.sum.empty() && tutorial.starts_with(a.next.sum);
  const std::string title = is_tutorial ? "the tutorial, " + std::string(places::tutorial_title) : of_the_list ? terminal::harmless(listed->title) : "'" + a.name + "'", is = a.next.called();

  out.bold = back ? "Go back to " + title + " " + is + "?" : a.now ? "Put in " + title + " " + is + "?" : "Put in " + title + "?";
  if (!theirs) say(&out.plain, r.owner + " asks for this, and not you.");
  if (is_tutorial && !a.now) say(&out.plain, places::tutorial_is);
  else if (of_the_list && !a.now) say(&out.plain, terminal::harmless(listed->is));
  else if (!a.now && !a.next.about.empty()) say(&out.plain, "Its maker says: " + quoted(a.next.about, 120));

  std::string from = is_tutorial           ? "Version " + is + ", which came with your WeaverOS."
                     : a.next.repo.empty() ? "From " + origin(a.next) + ", version " + is + ". Nobody here knows who made it."
                                           : "From " + places::shown(a.next.repo) + ", version " + is + (!of_the_list ? ". WeaverOS does not know whose page that is."
                                                                                                                 : listed->account && !a.next.account ? ". That address is on WeaverOS's own list, and WeaverOS could not find out whose page it is now. " + a.next.unsaid + "."
                                                                                                                 : ". It is on WeaverOS's own list, and from the account that the list has for it.");
  if (a.now) from += "\n\nYou have " + a.now.called() + (older ? ", which is NEWER." : ".") + " What it remembers goes on in this one" + (back ? "." : ", and `back " + a.name + "` brings " + a.now.called() + " back.");
  else if (apps::Keeps(_options.home, a.name).size()) from += " It is given what was kept here under this name before.";
  if (a.now && !back && from_the_same_hands(a) && !places::same_repo(a.now.repo, a.next.repo)) from += "\n\nThe one you have is from the same account, whose page was " + places::shown(a.now.repo) + " then.";
  say(&out.plain, from);
  if (const std::string unknown = hands_not_known(a); !unknown.empty()) say(&out.plain, terminal::harmless(unknown));

  // Each is a reason to say no, so all of them are here, and before what it can do.
  std::vector<std::string> careful;
  if (r.build != a.next.build) careful.emplace_back("Its code was changed on this PC after it was put here. Say no, unless you did that.");
  for (const Careful& each : careful_of(a.name)) careful.push_back(each.plain);
  if (!r.wants.empty()) careful.push_back("It says that it wants to " + r.wants + ". Your yes lets it run, and gives it none of that.");
  if (r.was_boxed && !r.boxed) careful.emplace_back("The one that runs now is boxed and could do no harm. This one could.");
  for (const std::string& each : careful) say(&out.plain, "CAREFUL: " + each);

  if (r.boxed && a.now && !a.now.boxed) say(&out.plain, "The one you have runs without a box. This one begins in its box.");
  say(&out.plain, r.boxed ? reaches_nothing : does_anything);
  if (r.boxed && speech_for(r.artifact, true) != what_a_window_needs()) say(&out.plain, "As root allowed, it may say more to the rest of WeaverOS than others may: \"More about it\" has what.");

  const std::string all_the_same = careful.empty() ? "" : ", all the same";
  out.yes = !r.boxed ? "Yes, I trust who made it" : back ? "Yes, go back" + all_the_same : "Yes, put it in" + all_the_same;
  out.no = has_another(r.name) ? "No, keep " + (a.now ? a.now.called() : "what runs") + "\nIt goes on as it is"
           : theirs            ? "No\nNothing of it stays here. You can ask for it again whenever you like"
                               : "No, and keep it out\nIt stays out, whoever asks for it, until you take that back" + std::string(RootPipe::there ? " as root" : "");
  out.bold = terminal::harmless(out.bold), out.plain = terminal::harmless(out.plain, true); // whoever wrote what is in it
  out.warns = !r.boxed || !careful.empty(), out.for_now = theirs;
  return out;
}

void Session::said_not_now(const Request& waits, const std::string& hand) {
  if (waits.kind != Request::Kind::Core && said_no(waits)) return;
  const Request r = waits; // it goes now
  const apps::App* a = r.kind == Request::Kind::Core ? nullptr : _apps.named(r.name);
  const std::string is = a && a->next ? " " + a->next.called() : "";
  _said_no[r.artifact] = r.build, write_rebuilds();
  drop_request(r.name, r.kind);
  remember_pieces(); // and what was unpacked of an application goes in the next turn, as nothing waits for it now (apps_turn)
  const std::string words = r.kind == Request::Kind::Core ? "the person said no to the new core, and this one goes on. `update`, typed by them, asks them again"
                                                          : "the person said no to '" + r.name + "'" + is + ": it is not put in, and nothing of it is left. They are asked again when they ask for it themselves";
  note(r.name, words + " (" + hand + ")", false);
  tell(_desk_id, Answered{r.name, false, words});
}

bool Session::said_no_to(const std::string& artifact, const std::string& build, const std::string& owner, std::string* words) const {
  const auto no = _said_no.find(artifact);
  if (no == _said_no.end() || is_person(owner)) return false;
  if (artifact == core_artifact) {
    if (no->second != build) return false; // of the session's own code each build is a question of its own
    return *words = "the person said no to this build of the core when they were asked by their own `update`. They can say `update` again; another build is asked about", true;
  }
  return *words = "the person said no to '" + artifact + "' when they had asked for it themselves. They can ask for it again, and nobody can for them", true;
}

} // namespace living
