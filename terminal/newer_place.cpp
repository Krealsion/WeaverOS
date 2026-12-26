// `update`: what there is that is newer, on a page over the places, and one Enter that has it. What looks and what brings it into the
// clone is kit/newer; it is built and put in as `update <words>` always did it, with the session's own question.
//
// What is taken is the commit that stood there when Enter was pressed. Nothing is brought here, built or put in without that.

#include "line_words.hpp"
#include "place.hpp"
#include "terminal.hpp"
#include "written.hpp"

#include <zengine/words.hpp>

#include <algorithm>
#include <ctime>
#include <format>

namespace terminal {

using Tone = PageRow::Tone;
using What = ToShow::What;
using Clock = std::chrono::steady_clock;
namespace fs = std::filesystem;
using zen::detail::utf8;

namespace {
constexpr const char* nowhere = "nowhere"; ///< the row that says so: with nothing newer, Enter only looks again
std::string first_seven(const std::string& commit) { return commit.substr(0, 7); }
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
  if (word == "update from" && place.empty()) return trouble("There is no place called '" + given + "' to update from. There are " + (my_agent().empty() ? "" : "`update from " + small(my_agent()) + "`, ") + "`update from github` and `update back`, and `update` shows what lies in each.");
  if (std::ranges::any_of(_errands, [](const auto& e) { return e->what() == "update"; }) || std::ranges::any_of(_todo, [](const auto& t) { return t.what == "update"; }))
    return trouble("One is on its way already" + (_under_way.empty() ? std::string(".") : ": " + _under_way + "."));
  if (word == "update" && !given.empty()) return then_kit("update", {"update", "--as", _settings.name, "--why", given});
  if (!is_clone()) return trouble("Here `update <a word or two>` puts the WeaverOS in that lies in " + utf8(Place::here().source) + ".");
  if (python().empty()) return trouble("A clone is built with Python, and there is none here: `needs build` gets what is missing.");
  if (!place.empty()) return have_newer(place, "", place == "back" ? "back" : "from " + small(given));
  look_for_newer();
  show_over({.what = What::Newer});
}

void Terminal::look_for_newer() {
  const Place& place = Place::here();
  _newer.all.clear(), _newer.here = {}, _newer.said.clear(), _newer.by_hand = _newer.whole = false;
  _newer.look = std::make_unique<Errand>("newer", start_of(python(), {"-B", utf8(place.source / "kit" / "newer" / "newer.py"), "look", "--agent", my_agent()}), place.source);
  _newer.look->on_news([w = waker()] { w.wake(); });
  _pages_old = true;
}

void Terminal::look_at_newer() {
  if (!_newer.look) return;
  for (const std::string& row : _newer.look->said()) {
    _pages_old = true;
    if (auto n = newer_of(row); !n) _newer.said = row; // it was no row: why it went wrong, the last of it
    else if (n->state == Newer::State::Here) _newer.here = std::move(*n);
    else _newer.all.push_back(std::move(*n));
  }
  if (const auto code = _newer.look->ended()) _newer.look.reset(), _newer.looked = now_is(), _newer.wrong = *code != 0, _pages_old = true;
  if (!_pages_old || !_shown.open || _shown.is.what != What::Newer || _newer.by_hand) return;
  // What is chosen by itself is what one would most likely have, and Enter counts only once that has been there for a moment.
  put_in_order(_newer.all);
  const std::string first = !_newer.all.empty() && _newer.all.front().state == Newer::State::Newer ? _newer.all.front().place : nowhere;
  if (std::string& chosen = _in[over_all].chosen; chosen != first) chosen = first, _shown.since = Clock::now();
}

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
  std::size_t wide = 0;
  const auto called = [](const Newer& n) { return n.place == "folder" || n.place == "back" ? n.name : "from " + n.name; };
  for (const Newer& n : _newer.all) wide = std::max(wide, called(n).size());
  for (const Newer& n : _newer.all) {
    const bool is = n.place == chosen, can = n.state == Newer::State::Newer || n.state == Newer::State::Back;
    PageRow r{.id = n.place, .words = in_short(n, 78), .right = can ? (n.version.empty() ? "" : n.version + "   ") + day_and_time(n.at) : "", .rows = 1, .column = int(wide) + 2};
    r.name = called(n);
    r.tone = n.state == Newer::State::Trouble ? Tone::Ask : can ? Tone::Plain : Tone::Faint;
    if (is && can) {
      r.rows = 0;
      const std::string many = n.commits == 1 ? "1 change" : std::format("{} changes", n.commits);
      r.more = n.place == "agent" ? many + ", written by an agent. It runs with your own rights, once you have it."
               : n.place == "web" ? many + ". It runs with your own rights, once you have it."
               : n.place == "back" ? "Your clone goes back to " + first_seven(n.commit) + ", and that one is built and put in."
                                   : n.all.empty() ? "" : n.all.front().words + ".";
    }
    page.rows.push_back(std::move(r));
    if (!is) continue;
    if (!n.why_not.empty()) page.rows.push_back({.words = "Not yet: " + n.why_not + ".", .tone = Tone::Ask, .with_it = true});
    if (_newer.whole)
      for (std::size_t i = n.place == "folder" ? 1 : 0; i < n.all.size(); ++i)
        page.rows.push_back({.words = n.all[i].whole.empty() ? n.all[i].words : n.all[i].whole, .tone = n.all[i].head ? Tone::Strong : Tone::Plain, .theirs = n.place == "agent" || n.place == "web", .with_it = true, .apart = n.all[i].head});
  }
  if (some && _newer.look) page.rows.push_back({.words = "Still looking elsewhere\xe2\x80\xa6", .tone = Tone::Faint});
  const Newer* n = chosen_newer();
  if (n && (n->state == Newer::State::Newer || n->state == Newer::State::Back)) {
    page.deeds.push_back({"Enter", n->state == Newer::State::Back ? "Go back to it" : n->place == "folder" ? "Build it, and go on in it" : "Have it", [this] { enter_newer(); }, true});
    if (!n->all.empty()) page.deeds.push_back({"Space", _newer.whole ? "Less" : n->place == "back" ? "What that takes away" : n->place == "folder" ? "Which files" : "All that is new in it", [this] { _newer.whole = !_newer.whole, _pages_old = true; }});
  } else if (!_newer.look) page.deeds.push_back({"Enter", "Look again", [this] { look_for_newer(); }, true});
  if (n && !_newer.look) page.deeds.push_back({"r", "Look again", [this] { look_for_newer(); }});
  page.deeds.push_back({"Escape", "Leave it", [this] { close_shown(); }});
  return page;
}

void Terminal::enter_newer() {
  const Newer* n = chosen_newer();
  if (!n) return;
  if (!n->why_not.empty()) return notice("not yet: " + n->why_not);
  const Newer is = *n;
  close_shown();
  if (is.place == "folder") return then_kit("update", {"update", "--as", _settings.name, "--why", "what is in my folder"});
  have_newer(is.place, is.commit, is.place == "back" ? "back to " + first_seven(is.commit) : "from " + is.name + ", " + first_seven(is.commit));
}

/// `commit` empty: whatever lies there, for who typed the place.
void Terminal::have_newer(const std::string& place, const std::string& commit, const std::string& why) {
  std::vector<std::string> args{"update", "--as", _settings.name, "--why", why, "--from", place};
  if (!commit.empty()) args.insert(args.end(), {"--commit", commit});
  then_kit("update", std::move(args));
  say(Said::By::Terminal, "", std::string(place == "back" ? "Your clone goes back a step" : "It comes into your clone") + ", is built, and then WeaverOS asks you once, about its core. You can go on meanwhile; the newer window opens by itself.");
}

} // namespace terminal
