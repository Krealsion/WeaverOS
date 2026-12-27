// `update`: what there is that is newer, on a page over the places, and one Enter that has it. What looks and what brings it into the
// clone is kit/newer; it is built and put in as `update <words>` always did it, with the session's own question.
//
// What is taken is the commit that stood there when Enter was pressed. Nothing is brought here, built or put in without that.

#include "line_words.hpp"
#include "place.hpp"
#include "terminal.hpp"
#include "written.hpp"

#include <places.hpp>

#include <zengine/words.hpp>

#include <algorithm>
#include <ctime>
#include <format>
#include <fstream>

namespace terminal {

using Tone = PageRow::Tone;
using What = ToShow::What;
using Clock = std::chrono::steady_clock;
namespace fs = std::filesystem;
using zen::detail::utf8;

namespace {
constexpr const char* nowhere = "nowhere"; ///< the row that says so: with nothing newer, Enter only looks again
/// A commit as it is said; a version is one whole.
std::string first_seven(const std::string& commit) { return commit.size() < 40 ? commit : commit.substr(0, 7); }
std::int64_t now_is() { return std::int64_t(std::time(nullptr)); }
std::string day_and_time(std::int64_t at) { return at > 0 ? told_when(at, now_is()) : std::string{}; }
} // namespace

std::string Terminal::my_agent() const { return !_outbox.who.empty() ? _outbox.who : _settings.prose_to; }

/// Whether this WeaverOS is a clone, which is built here: only that one has a folder of an agent's to go on from.
bool Terminal::is_clone() const {
  std::error_code none;
  return fs::exists(Place::here().source / "kit" / "newer" / "newer.py", none) && fs::exists(Place::here().source / "CMakeLists.txt", none);
}

void Terminal::update_word(const std::string& word, const std::string& given) {
  const auto trouble = [&](const std::string& words) { return say(Said::By::Trouble, "", words); };
  const std::string place = word == "update back" ? "back" : word == "update from" ? place_meant(given, my_agent()) : "";
  if (!is_clone() && (place == "back" || place == "agent" || (word == "update from" && place.empty())))
    return trouble(place == "back" ? "This WeaverOS was installed, and the one before it is not kept here. Its own installer puts that one back: " + living::places::shown(living::places::weaveros_repo) + "/releases." : "`update` asks GitHub, which is the one place where a WeaverOS that was installed finds a newer one.");
  if (word == "update from" && place.empty()) return trouble("There is no place called '" + given + "' to update from. There are " + (my_agent().empty() ? "" : "`update from " + small(my_agent()) + "`, ") + "`update from github` and `update back`, and `update` shows what lies in each.");
  if (std::ranges::any_of(_errands, [](const auto& e) { return e->what() == "update"; }) || std::ranges::any_of(_todo, [](const auto& t) { return t.what == "update"; }))
    return trouble("One is on its way already" + (_under_way.empty() ? std::string(".") : ": " + _under_way + "."));
  if (word == "update" && !given.empty()) return then_kit("update", {"update", "--as", _settings.name, "--why", given});
  if (is_clone() && python().empty()) return trouble("A clone is built with Python, and there is none here: `needs build` gets what is missing.");
  if (!place.empty()) return have_newer(place, "", place == "back" ? "back" : "from " + small(given));
  look_for_newer();
  show_over({.what = What::Newer});
}

std::unique_ptr<Errand> Terminal::ask_for_newer(std::vector<std::string> args) {
  const Place& place = Place::here();
  const bool clone = is_clone();
  if (clone) args.insert(args.begin(), {"-B", utf8(place.source / "kit" / "newer" / "newer.py")});
  else args = {"--chore", args.front() == "look" ? "newer-look" : "newer-peek"};
  auto out = std::make_unique<Errand>("newer", start_of(clone ? python() : place.file, args), place.source);
  out->on_news([w = waker()] { w.wake(); });
  return out;
}

void Terminal::look_for_newer() {
  _newer.all.clear(), _newer.here = {}, _newer.said.clear(), _newer.by_hand = false, _newer.whole.reset();
  _newer.look = ask_for_newer({"look", "--agent", my_agent()});
  _pages_old = true;
}

void Terminal::look_at_newer() {
  if (!_newer.look) return;
  for (const std::string& row : _newer.look->said()) {
    _pages_old = true;
    if (auto n = newer_of(row); !n) _newer.said = row; // it was no row: why it went wrong, the last of it
    else if (n->state == Newer::State::Here) _newer.here = std::move(*n);
    else {
      if (n->state == Newer::State::Newer && !n->commit.empty()) newer_is_seen(n->commit);
      _newer.all.push_back(std::move(*n));
    }
  }
  if (const auto code = _newer.look->ended()) _newer.look.reset(), _newer.looked = now_is(), _newer.wrong = *code != 0, _pages_old = true;
  if (!_pages_old || !_shown.open || _shown.is.what != What::Newer || _newer.by_hand) return;
  // What is chosen by itself is what one would most likely have, and Enter counts only once that has been there for a moment.
  put_in_order(_newer.all);
  const std::string first = !_newer.all.empty() && _newer.all.front().state == Newer::State::Newer ? _newer.all.front().place : nowhere;
  if (std::string& chosen = _in[over_all].chosen; chosen != first) chosen = first, _shown.since = Clock::now();
}

/// Whether an Enter alone does not have it: whose page it is from is not known. In a clone the page is one that somebody chose, and it is only said.
bool Terminal::first_asks(const Newer& n) const { return !n.whose.empty() && n.why_not.empty() && !is_clone(); }

const Newer* Terminal::chosen_newer() const {
  const auto in = _in.find(over_all);
  const auto at = in == _in.end() ? _newer.all.end() : std::ranges::find(_newer.all, in->second.chosen, &Newer::place);
  return at == _newer.all.end() ? nullptr : &*at;
}

Page Terminal::newer_page() {
  Page page;
  page.widest = 118;
  const std::string chosen = _in[over_all].chosen;
  const Newer& here = _newer.here;
  put_in_order(_newer.all);
  const bool some = !_newer.all.empty() && _newer.all.front().state == Newer::State::Newer;
  page.title = some ? "A newer WeaverOS" : "WeaverOS";
  if (!here.commit.empty()) page.count = "you have " + first_seven(here.commit) + (here.at ? ", since " + day_and_time(here.at) : "") + (here.branch.empty() ? "" : ", on your branch " + here.branch);
  if (!some) {
    PageRow r{.id = nowhere};
    r.words = _newer.look ? "Looking\xe2\x80\xa6" : _newer.wrong && _newer.all.empty() ? "It could not be looked for: " + _newer.said : "There is nothing newer.";
    r.tone = _newer.wrong && !_newer.look && _newer.all.empty() ? Tone::Bad : Tone::Strong;
    if (!_newer.look) r.right = "looked " + day_and_time(_newer.looked);
    page.rows.push_back(std::move(r));
  }
  // What is new in the only one there is stands there at once, where all of it has room.
  bool whole = _newer.whole.value_or(false);
  if (!_newer.whole && some && std::ranges::count(_newer.all, Newer::State::Newer, &Newer::state) == 1 && _newer.all.front().place == chosen && _newer.all.front().place != "folder")
    whole = double(_newer.all.front().all.size() + _newer.all.size() + 5) * theme.text_size * 1.5 < _in[over_all].view->body().box().height;
  std::size_t wide = 0;
  const auto called = [](const Newer& n) { return n.place == "folder" || n.place == "back" ? n.name : "from " + n.name; };
  for (const Newer& n : _newer.all) wide = std::max(wide, called(n).size());
  for (const Newer& n : _newer.all) {
    const bool is = n.place == chosen, can = n.state == Newer::State::Newer || n.state == Newer::State::Back;
    PageRow r{.id = n.place, .words = in_short(n, 78), .right = can ? n.version + (n.version.empty() || !n.at ? "" : "   ") + day_and_time(n.at) : "", .rows = 1, .column = int(wide) + 2};
    r.name = called(n);
    r.tone = n.state == Newer::State::Trouble ? Tone::Ask : can ? Tone::Plain : Tone::Faint;
    if (n.state == Newer::State::Trouble) r.rows = 0; // all of why
    if (is && can) {
      r.rows = 0;
      const std::string many = n.commits == 1 ? "1 change" : std::format("{} changes", n.commits);
      r.more = n.place == "agent" ? many + ", written by an agent. It runs with your own rights, once you have it."
               : n.place == "web" && !is_clone() ? std::string(n.whose.empty() ? "It comes from WeaverOS's own page at GitHub, and goes into" : "It lies at the address of WeaverOS's own page at GitHub, and would go into") + " the place of this one. What you made stays, and what is open comes back."
               : n.place == "web" ? many + ". It runs with your own rights, once you have it."
               : n.place == "back" ? "Your clone goes back to " + first_seven(n.commit) + ", and that one is built and put in."
                                   : n.all.empty() ? "" : n.all.front().words + ".";
    }
    page.rows.push_back(std::move(r));
    if (!is) continue;
    if (!n.why_not.empty()) page.rows.push_back({.words = "Not yet: " + n.why_not + ".", .tone = Tone::Ask, .with_it = true});
    if (!n.whose.empty()) page.rows.push_back({.words = n.whose, .tone = Tone::Ask, .with_it = true});
    if (whole)
      for (std::size_t i = n.place == "folder" ? 1 : 0; i < n.all.size(); ++i)
        page.rows.push_back({.words = n.all[i].whole.empty() ? n.all[i].words : n.all[i].whole, .tone = n.all[i].head ? Tone::Strong : Tone::Plain, .theirs = n.place == "agent" || n.place == "web", .with_it = true, .apart = n.all[i].head});
  }
  if (some && _newer.look) page.rows.push_back({.words = "Still looking elsewhere\xe2\x80\xa6", .tone = Tone::Faint});
  if ((_newer.whole.value_or(false) || (!some && !_newer.look)) && !here.words.empty())
    page.rows.push_back({.words = "Your clone knows no place on the web. This line, in a shell, has `update` look there, too: " + here.words, .tone = Tone::Faint, .apart = true});
  const Newer* n = chosen_newer();
  if (n && (n->state == Newer::State::Newer || n->state == Newer::State::Back)) {
    if (first_asks(*n)) page.deeds.push_back({"Enter", "Look again", [this] { look_for_newer(); }, true}), page.deeds.push_back({"y", "Have it all the same", [this] { enter_newer(); }});
    else page.deeds.push_back({"Enter", n->state == Newer::State::Back ? "Go back to it" : n->place == "folder" ? "Build it, and go on in it" : "Have it", [this] { enter_newer(); }, true});
    if (!n->all.empty()) page.deeds.push_back({"Space", whole ? "Less" : n->place == "back" ? "What that takes away" : n->place == "folder" ? "Which files" : "All that is new in it", [this, whole] { _newer.whole = !whole, _pages_old = true; }});
  } else if (!_newer.look) page.deeds.push_back({"Enter", "Look again", [this] { look_for_newer(); }, true});
  if (n && !_newer.look && !first_asks(*n)) page.deeds.push_back({"r", "Look again", [this] { look_for_newer(); }});
  page.deeds.push_back({"Escape", "Leave it", [this] { close_shown(); }});
  return page;
}

void Terminal::enter_newer() {
  const Newer* n = chosen_newer();
  if (!n) return;
  if (!n->why_not.empty()) return notice("not yet: " + n->why_not);
  const Newer is = *n;
  close_shown();
  if (!is_clone()) return have_newer(is.place, is.version + " " + is.commit, "");
  if (is.place == "folder") return then_kit("update", {"update", "--as", _settings.name, "--why", "what is in my folder"});
  have_newer(is.place, is.commit, is.place == "back" ? "back to " + first_seven(is.commit) : "from " + is.name + ", " + first_seven(is.commit));
}

// ---- the word at the top ----

/// Whether something newer lies there, asked for behind the window: the agent's folder by the time of its bundle, each few minutes, and
/// the web a few times a day, where the person's file says so. Nothing is brought here for it.
void Terminal::whether_newer() {
  const bool checked = !Place::here().told.empty();
  if (_newer.peek) {
    for (const std::string& row : _newer.peek->said())
      if (auto n = newer_of(row); n && n->state == Newer::State::Newer && n->commit != _newer.seen) _newer.lies = std::move(*n);
    if (_newer.peek->ended()) _newer.peek.reset();
    return;
  }
  const auto now = Clock::now();
  if (_newer.next == Clock::time_point{}) { // not in its first seconds, in which there is enough to do
    _newer.next = now + std::chrono::seconds(checked ? 0 : 20);
    if (std::ifstream in(Place::here().own() / "newer.txt"); in) in >> _newer.seen >> _newer.web;
  }
  if (now < _newer.next || _newer.look || !_errands.empty()) return;
  _newer.next = now + (checked ? std::chrono::milliseconds(300) : std::chrono::milliseconds(std::chrono::minutes(3)));
  const bool clone = is_clone();
  std::vector<std::string> args{"peek", "--agent", my_agent()};
  const std::size_t none = args.size();
  if (const std::string folder = _options.words("outbox"); clone && !folder.empty()) {
    const Looks::Is is = _looks->at(utf8(zen::detail::path_of(folder) / "next" / "ready.bundle"));
    if (!is.known) _newer.next = now + std::chrono::seconds(checked ? 0 : 2); // it is looked at behind this
    const std::string from = is.there ? std::format("{} {} {}", folder, is.size, is.when.time_since_epoch().count()) : "";
    if (is.known && from != _newer.from) {
      _newer.from = from;
      if (is.there) args.push_back("agent");
    }
  }
  constexpr std::int64_t each_so_often = 6 * 3600;
  if (_options.yes("newer_from_web") && now_is() - _newer.web >= each_so_often) _newer.web = now_is(), keep_newer(), args.push_back("web");
  if (args.size() == none || (clone && python().empty())) return;
  _newer.peek = ask_for_newer(std::move(args));
}

/// The installer has put a newer one where this one lies. What runs is still this one: all of it begins anew, as by `restart`, which was
/// what the Enter was for, unless something runs in a tab.
void Terminal::newer_is_put_in() {
  _newer_said = true;
  if (const std::string names = still_running(); !names.empty())
    return say(Said::By::Terminal, "", "The newer WeaverOS is in its place, and opens when nothing runs in tabs any more: " + names + ". `restart` then, or `restart now`, which ends them.");
  if (!session_is_up()) return void(_again = true);
  const bool open = desk_tab() >= 0;
  without_desk("restart", false, [this, open] { _desk_again = open, then_kit("restart", {"restart", "--as", _settings.name}); });
}
void Terminal::newer_is_seen(const std::string& commit) {
  _newer.lies = {};
  if (_newer.seen == commit) return;
  _newer.seen = commit, keep_newer();
}
void Terminal::keep_newer() const { (void)write_whole(Place::here().own() / "newer.txt", std::format("{}\n{}\n", _newer.seen.empty() ? "none" : _newer.seen, _newer.web)); }
std::string Terminal::newer_word() const { return _newer.lies.commit.empty() || !_under_way.empty() || _shown.open ? "" : "a newer WeaverOS: `update`"; }

/// `commit` empty: whatever lies there, for who typed the place.
void Terminal::have_newer(const std::string& place, const std::string& commit, const std::string& why) {
  if (!is_clone()) { // its version and the sum of its installer, as they were shown
    const std::size_t at = commit.find(' ');
    std::vector<std::string> args{"newer-take"};
    if (at != std::string::npos) args.insert(args.end(), {commit.substr(0, at), commit.substr(at + 1)});
    _newer.put_in = true, then_kit("update", std::move(args));
    return say(Said::By::Terminal, "", "It is fetched, held against the sum that is published with it, and put into the place of this one. You can go on meanwhile. Then WeaverOS closes for some seconds, and comes back as the newer one, with all that is open now.");
  }
  std::vector<std::string> args{"update", "--as", _settings.name, "--why", why, "--from", place};
  if (!commit.empty()) args.insert(args.end(), {"--commit", commit});
  then_kit("update", std::move(args));
  say(Said::By::Terminal, "", std::string(place == "back" ? "Your clone goes back a step" : "It comes into your clone") + ", is built, and then WeaverOS asks you once, about its core. You can go on meanwhile; the newer window opens by itself.");
}

} // namespace terminal
