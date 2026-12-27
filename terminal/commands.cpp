#include "commands.hpp"

#include <zengine/kept.hpp>

#include <algorithm>
#include <charconv>
#include <format>

namespace terminal {

namespace {

using What = Wants::What;
using Lines = std::vector<std::string>;

std::string text(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Text) ? c->as_text() : std::string{};
}
std::int64_t whole(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Int) ? c->as_int() : 0;
}
bool yes(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Bool) && c->as_bool();
}
const loom::Cell::Array& list(const loom::Value& v, const char* field) {
  static const loom::Cell::Array none;
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::List) ? c->as_list() : none;
}
Lines lines_of(const std::string& words) {
  Lines out;
  for (std::size_t at = 0; at <= words.size();) {
    const std::size_t end = std::min(words.find('\n', at), words.size());
    out.push_back(words.substr(at, end - at));
    at = end + 1;
  }
  while (out.size() > 1 && out.back().empty()) out.pop_back();
  return out;
}
std::string joined(const loom::Cell::Array& texts) {
  std::string out;
  for (const loom::Cell& c : texts) out += (out.empty() ? "" : ", ") + c.as_text();
  return out;
}

Lines show_status(const loom::Value& v) {
  Lines out{std::format("WeaverOS runs since {}, and {}", text(v, "started"),
                        yes(v, "developer") ? "is in developer mode: what is loaded runs without asking you." : "asks you before anything from others runs.")};
  out.push_back(list(v, "pieces").empty() ? "Nothing is open. `apps` shows what you have, and what you could have." : "In it:");
  for (const loom::Cell& c : list(v, "pieces")) {
    const loom::Value& p = *c.as_message();
    const std::string trouble = text(p, "trouble");
    std::string how = !trouble.empty() ? "in trouble" : !yes(p, "shown") ? "put away" : yes(p, "paused") ? "paused" : "open";
    if (yes(p, "watched")) how += ", and takes each newer build";
    out.push_back(std::format("  {:<16} {}", text(p, "name"), how));
    if (!trouble.empty()) out.push_back("    TROUBLE: " + trouble);
  }
  for (const loom::Cell& w : list(v, "weaves")) out.push_back("  " + w.as_text() + ", with no window");
  const std::string guests = joined(list(v, "guests"));
  out.push_back("Here now: " + (guests.empty() ? "nobody" : guests) + ".");
  out.push_back(std::format("What it keeps is in {}. It is process {}.", text(v, "home"), whole(v, "pid")));
  return out;
}
Lines show_apps(const loom::Value& v) { return lines_of(text(v, "words")); } // the session's own words, which an agent is told too
Lines show_live(const loom::Value& v) {
  Lines out;
  for (const loom::Cell& c : list(v, "changed")) {
    const loom::Value& x = *c.as_message();
    out.push_back(std::format("{:>3}. {}  {} is {}, and was {}: {}, {}", whole(x, "n"), text(x, "name"), text(x, "path"), text(x, "now"), text(x, "was"), text(x, "by"), text(x, "at")));
    if (!text(x, "state").empty()) out.push_back("     " + text(x, "state"));
  }
  return out.empty() ? Lines{"Nothing is changed live. `live <name>` shows what an open application keeps."} : out;
}
Lines show_done(const loom::Value& v) { return {std::format("done: {} saw it at step {}", text(v, "piece"), whole(v, "step"))}; }
Lines show_picture(const loom::Value& v) {
  return {std::format("{}  {}x{}, step {}", text(v, "file"), whole(v, "width"), whole(v, "height"), whole(v, "step"))};
}
Lines show_words(const loom::Value& v) {
  Lines out;
  for (const loom::Cell& c : list(v, "words")) out.push_back(text(*c.as_message(), "text"));
  return out.empty() ? Lines{"(no words on its window)"} : out;
}
Lines show_notes(const loom::Value& v) {
  Lines out;
  for (const loom::Cell& c : list(v, "notes")) {
    const loom::Value& n = *c.as_message();
    const std::string piece = text(n, "piece");
    out.push_back(std::format("{} {}{}: {}", text(n, "at"), yes(n, "trouble") ? "TROUBLE " : "", piece.empty() ? "session" : piece, text(n, "words")));
  }
  out.push_back(std::format("(next: --since {})", whole(v, "next")));
  return out;
}
Lines show_letters(const loom::Value& v) {
  Lines out;
  for (const loom::Cell& c : list(v, "letters")) {
    const loom::Value& l = *c.as_message();
    const std::string about = text(l, "about");
    Lines words = lines_of(text(l, "text"));
    words.front() = std::format("#{} {} {} -> {}{}: {}", whole(l, "n"), text(l, "at"), text(l, "from"), text(l, "to"),
                                about.empty() ? "" : " on " + about, words.front());
    out.insert(out.end(), words.begin(), words.end());
  }
  if (const std::string words = text(v, "words"); !words.empty()) out.push_back(words);
  if (out.empty()) out.push_back("no letters");
  return out;
}
Lines show_alerts(const loom::Value& v) {
  Lines out;
  for (const loom::Cell& c : list(v, "all")) {
    const loom::Value& a = *c.as_message();
    const std::string seen = text(a, "seen");
    out.push_back(std::format("#{} {} {} -> {}: {}  [{}]", whole(a, "n"), text(a, "at"), text(a, "from"), text(a, "to"), lines_of(text(a, "text")).front(), seen.empty() ? "not seen yet" : "seen " + seen));
  }
  if (out.empty()) out.push_back("no alerts");
  return out;
}
Lines show_said(const loom::Value& v) { return lines_of((yes(v, "ok") ? "" : "refused: ") + text(v, "words")); }
Lines show_people(const loom::Value& v) {
  Lines out;
  const auto& all = list(v, "all");
  for (const loom::Cell& c : all) {
    const loom::Value& p = *c.as_message();
    const std::string owner = text(p, "owner"), held = text(p, "held");
    out.push_back(std::format("{:<14} {}{}{}{}", text(p, "name"), text(p, "kind"), owner.empty() ? "" : ", " + owner + "'s", yes(p, "here") ? "" : ", not here now",
                              held.empty() ? "" : "  HELD: " + held));
    if (all.size() > 1) continue;
    for (const auto& [field, says] : {std::pair{"says", "may say"}, {"build", "build"}, {"file", "from"}})
      if (const std::string t = text(p, field); !t.empty()) out.push_back(std::string("  ") + says + ": " + t);
  }
  if (const std::string words = text(v, "words"); !words.empty()) out.push_back(words);
  return out;
}
Lines show_log(const loom::Value& v) {
  if (!yes(v, "ok")) return lines_of("refused: " + text(v, "words"));
  const std::string of = text(v, "of");
  Lines out{of.empty() ? "(the shared log, which every agent reads)" : "(" + of + "'s own log)"};
  for (const loom::Cell& c : list(v, "entries")) {
    const loom::Value& e = *c.as_message();
    const std::string by = text(e, "by");
    Lines words = lines_of(text(e, "words"));
    words.front() = std::format("#{} {} {}{}{}", whole(e, "n"), text(e, "at"), yes(e, "trouble") ? "TROUBLE " : "", by.empty() ? "" : "[" + by + "] ", words.front());
    out.insert(out.end(), words.begin(), words.end());
  }
  if (out.size() == 1) out.push_back("(nothing)");
  return out;
}

Lines show_root(const loom::Value& v) {
  return {"ROOT " + text(v, "letters") + ": Windows asks now whether weaveros-root.exe may make changes. The red window that comes then shows these four letters. If it shows others, or Windows asks when you did not, say no."};
}

Lines show_got(const loom::Value& v) {
  if (text(v, "state") != "found") return {text(v, "state") + " " + text(v, "words")};
  Lines out = lines_of(text(v, "value"));
  out.push_back(std::format("({}; written by {} at {})", text(v, "shape").empty() ? "no shape" : text(v, "shape"), text(v, "writer"), text(v, "at")));
  return out;
}
Lines show_keys(const loom::Value& v) {
  Lines out;
  for (const loom::Cell& c : list(v, "keys")) out.push_back(c.as_text());
  return out.empty() ? Lines{"(none) " + text(v, "words")} : out;
}

const Wants tag{"tag", What::Number, "0", false, "--tag"};
const Wants of{"of", What::Word, "", false, "--of"};
constexpr const char *desk = "living.desk", *mail = "living.mail", *store = "living.store", *logs = "living.log";

} // namespace

const Command& live_line(LiveLine what) {
  static const Command all{"live", "all that was changed live, in any application", desk, "living.LookLive", {{"name", What::Word, "", false}}, show_live, 30, 1, {{"seen", ""}, {"colour", ""}}};
  static const Command change{"live", "one value of it is to be another, while it runs", desk, "living.ChangeLive", {{"name"}, {"path"}, {"sure", What::Flag, "", false, "--sure"}, {"to", What::Rest}}, nullptr, 60};
  static const Command end{"live", "what was changed live is taken back, or kept", desk, "living.EndLive",
                           {{"name"}, {"n", What::Number, "0", false}, {"keep", What::Flag, "", false, "--keep"}, {"all", What::Flag, "", false, "--all"}, {"sure", What::Flag, "", false, "--sure"}}, nullptr, 60};
  static const Command give{"live", "what is yours of it, as a small file to hand on", desk, "living.GiveSettings", {{"name"}, {"as"}, {"only", What::Rest, "", false}}, nullptr, 30};
  static const Command lay{"live", "such a file is laid on it: each row is a change of yours, and can be taken back", desk, "living.LaySettings", {{"name"}, {"path", What::Path}}, nullptr, 60};
  switch (what) {
  case LiveLine::All: return all;
  case LiveLine::Change: return change;
  case LiveLine::Give: return give;
  case LiveLine::Lay: return lay;
  default: return end;
  }
}

const Command& keep_line() {
  static const Command keep{"open", "the next version of an application, out of the text that it runs by", desk, "living.KeepText", {{"name"}}, nullptr, 60};
  return keep;
}

const std::vector<Command>& commands() {
  static const std::vector<Command> all{
      {"status", "what runs, how it is, and who is here", desk, "living.AskStatus", {}, show_status},
      {"load", "open an application from the file that a build made, while you work on it", desk, "living.Load",
       {{"name"}, {"path", What::Path}, {"assets", What::Path, "", false, "--assets"}, {"watch", What::Flag, "", false, "--watch"}}},
      {"apps", "your applications, and those you could have; or all of one", desk, "living.LookApps", {{"name", What::Word, "", false}}, show_apps},
      {"get", "have an application from the list, or a newer one of what you have: it is fetched from GitHub, and you are asked before one that is new here runs. `get` alone looks for newer ones, and changes nothing", desk, "living.Get", {{"name", What::Word, "", false}}, nullptr, 3600},
      {"take", "put in an application that somebody built, from its .zip, or a newer one of it; one that is new here runs once you allow it", desk, "living.Take", {{"path", What::Path}}, nullptr, 300},
      {"launch", "open an application that is installed, or show its window again", desk, "living.Launch", {{"name"}}},
      {"close", "close an application or a piece, what it keeps put down first. `close` alone is `quit`", desk, "living.Unload", {{"name"}}},
      {"back", "an application's version before runs again, with what is kept now; `--as-it-was`: with what was kept then, and what is kept now is set aside", desk, "living.Back",
       {{"name"}, {"as_it_was", What::Flag, "", false, "--as-it-was"}}},
      {"trust", "let an application out of its box, once you say yes in the session's window: this version then runs as a program, which can do all that you can; `trust garden back` puts it into its box again", desk, "living.Trust",
       {{"name"}, {"back", What::Flag, "", false, "back"}}, nullptr, 900},
      {"move", "take the folder of an application that you work on elsewhere, while it is open: `move garden D:\\things` says what would be done, `move garden D:\\things now` does it, and `move garden back` is the way back", desk, "living.Move",
       {{"name"}, {"to", What::Place}, {"now", What::Flag, "", false, "now"}}, nullptr, 120},
      {"live", "what an open application keeps, as it is now, in a place beside your line, each value of it to be changed while it runs; `live garden watered 7` changes one from here, `live garden back` takes the last back, `live garden keep` lets it stand, `live garden give spring` makes a small file of what you set of it, and `live garden lay` with the path of one lays that on it", "", "", {{"name", What::Word, "", false}, {"path", What::Word, "", false}, {"to", What::Rest, "", false}}},
      {"drop", "take an application out, and what you decided about it; it asks about what it kept", desk, "living.Drop",
       {{"name"}, {"keep", What::Flag, "", false, "--keep"}, {"delete_kept", What::Flag, "", false, "--delete-kept"}}},
      {"reload", "new code under a running piece; what it keeps goes on", desk, "living.Reload",
       {{"name"}, {"path", What::Path, "", false}}},
      {"unload", "take a piece out, its state put down first", desk, "living.Unload", {{"name"}}},
      {"load-weave", "load a weave with no window at a role of its own", desk, "living.LoadWeave",
       {{"name"}, {"path", What::Path}, {"role"}, {"watch", What::Flag, "", false, "--watch"}}},
      {"unload-weave", "take a weave out, what it keeps put down first", desk, "living.UnloadWeave", {{"name"}}},
      {"do", "press:Space, hold:Left, type:words, click:words, click:x,y and the like, in a piece", desk, "living.Do",
       {{"piece"}, {"doing", What::Each}}, show_done},
      {"drive", "pause, play, again, show, put-away or step a piece", desk, "living.Drive", {{"piece"}, {"what"}}},
      {"picture", "a picture of a piece's window; says where it is", desk, "living.TakePicture", {{"piece"}}, show_picture},
      {"read", "the words on a piece's window", desk, "living.Read", {{"piece"}}, show_words},
      {"notes", "what a piece, or the whole session, said", desk, "living.ReadNotes",
       {{"piece", What::Word, "", false}, {"since", What::Number, "0", false, "--since"}}, show_notes},
      {"keep", "put every piece's state down now", desk, "living.Keep", {}},
      {"post", "a letter: to a name, several (a,b), or all", mail, "living.mail.Post",
       {{"to"}, {"about", What::Word, "", false, "--about"}, tag, {"text", What::Rest}}, show_said},
      {"mail", "the letters you may read, or a conversation whole", mail, "living.mail.Take",
       {{"since", What::Number, "0", false, "--since"}, {"about", What::Word, "", false, "--about"}, tag}, show_letters},
      {"alerts", "the letters that call somebody, for you and from you, each with when it was seen", mail, "living.mail.LookAlerts", {tag}, show_alerts, 30, 1, {{"hears", "false"}}},
      {"store-put", "keep a value under a key in your own private space", store, "living.store.Put",
       {{"key"}, {"shape", What::Word, "", false, "--shape"}, tag, {"value", What::Rest}}, show_said},
      {"store-get", "what your own private space keeps under a key", store, "living.store.Get", {{"key"}, tag}, show_got},
      {"store-keys", "the keys your own private space keeps", store, "living.store.Keys", {{"prefix", What::Word, "", false}, tag}, show_keys},
      {"store-drop", "take a key out of your own private space", store, "living.store.Drop", {{"key"}, tag}, show_said},
      {"who", "who is here, or what one of them is and may say", desk, "living.Who", {{"name", What::Word, "", false}}, show_people},
      {"log", "the last of the shared log; `--of me` is your own, `--of root` what was done as root", logs, "living.log.Look",
       {{"most", What::Number, "30", false}, of, tag}, show_log, 30, 1, {{"words", ""}, {"since", "-1"}}},
      {"log find", "what a log says with these words in it", logs, "living.log.Look", {of, tag, {"words", What::Rest}}, show_log, 30, 1, {{"since", "-1"}, {"most", "100"}}},
      {"log show", "one entry, by its number", logs, "living.log.Show", {{"n", What::Number}, of, tag}, show_log},
      {"log follow", "what comes into a log, as it comes; `log stop` ends it", logs, "living.log.Look", {of, tag}, show_log, 30, 1, {{"words", ""}, {"since", "-1"}, {"most", "5"}}},
      {"log note", "put a line into the shared log, for every agent", logs, "living.log.Write", {{"words", What::Rest}}, show_log, 30, 1, {{"of", ""}, {"tag", "0"}}},
      {"logs", "the logs, to look through and to follow, in a tab; `open logs`: in a window", "", "", {{"words", What::Rest, "", false}}},
      {"needs", "what WeaverOS wants from outside, and getting what is missing, in a tab: `needs applications`, `agents`, `git`, `native` or `build`", "", "", {{"words", What::Rest, "", false}}},
      {"push", "your repositories, what each has that was not sent yet, and the sending of it after your yes, in a tab; `open push`: in a window", "", "", {{"words", What::Rest, "", false}}},
      {"pulls", "the pull requests that are open in your repositories, to read, to answer and to merge, in a tab", "", "", {{"words", What::Rest, "", false}}},
      {"commit", "what is changed in your repositories and in no commit yet, and the commit of it after your yes, in a tab", "", "", {{"words", What::Rest, "", false}}},
      {"commits", "what is new in your repositories since it was last sent, in a tab; `commits --since yesterday`: since then", "", "", {{"words", What::Rest, "", false}}},
      {"run", "a text program, in a tab of this window", "", "", {{"program", What::Rest}}},
      {"shell", "a line for PowerShell, or for your own shell on Linux: typed there, in a tab, and not entered. `shell` alone opens one, and a line like `git status` is one without it", "", "", {{"line", What::Rest, "", false}}},
      {"open", "a text program in a window of its own, which goes on without this one. Or an application that is made of a text, to change it while it runs: `open garden`, and then `open garden keep` or `open garden back`", "", "", {{"program", What::Rest}}},
      {"desk", "your desk, in a tab of its own; Ctrl+Shift+D goes there and back. A line that is picked in it comes to the prompt here", "", "", {}},
      {"desk-is", "where the desk is: its desk.py", "", "", {{"path", What::Rest}}},
      {"hold", "turn an agent away, or `all` of them, until you lift it", desk, "living.Hold", {{"name"}, {"why", What::Rest, "", false}}},
      {"lift", root_is_there ? "root's: lifts a hold or a denial; type `root` first" : "lift a hold or a denial, once you say so in the session's dialog", desk, "living.Lift", {{"name"}}, nullptr, root_is_there ? 30.0 : 900.0},
      {"presses", "whether the session's dialog on Linux takes what a program presses in it; `allow`, once you have seen its warning, and `refuse`", desk, "living.Presses", {{"how", What::Word, "", false}}},
      {"root", root_is_there ? "the host's own console, for what is to be allowed, denied, lifted or watched; Windows asks you first" : "the host's own console: there is none on Linux yet", desk, "living.OpenRoot", {}, show_root},
      {"approvals", "what waits for you, and what is decided", desk, "living.LookApprovals", {}},
      {"approvals list", "the same", desk, "living.LookApprovals", {}},
      {"approvals wait", "say when you have answered about one", desk, "living.AwaitApproval", {{"name"}}, nullptr, 900},
      {"approvals seed-running", "be asked to allow everything that runs now", desk, "living.AskSeed", {{"why", What::Rest, "", false}}, nullptr, 900},
      {"hand-over", "put a new session core in this one's place", desk, "living.HandOver", {{"core", What::Path}, {"why", What::Rest}}, nullptr, 120},
      {"shutdown", "end the session; its keeper starts it again", desk, "living.Shutdown", {{"why", What::Rest}}},

      // What needs no session, done here or by weaveros.py.
      {"begin", "what there is to begin with: the tutorial, and applications you could have, to choose from", "", "", {}},
      {"tour", "the house, shown in seven rooms: ten minutes, and one game all the way through. `tour` goes on where you were, `tour 4` goes into that room", "", "", {{"room", What::Word, "", false}}},
      {"start", "start the session, and its keeper", "", "", {}},
      {"stop", "end all of WeaverOS: your applications, the session they run in, and its keeper. `start` begins it again, with what you had", "", "", {}},
      {"restart", "begin the session and this terminal anew, with what they keep: the newest of each runs then", "", "", {}},
      {"restart now", "the same, and what still runs in tabs ends, and a session that gives no answer", "", "", {}},
      {"update", "what there is that is newer, and where: one Enter has it. With a word or two behind it: what lies here is built, and put into the running session", "", "", {{"why", What::Rest, "", false}}},
      {"update from", "what is newer there, without looking at it first: your agent by its name, or `github`", "", "", {{"place", What::Rest}}},
      {"update back", "the WeaverOS that you had before the last one", "", "", {}},
      {"add", "let someone into the session, by a name", "", "", {{"name"}}},
      {"pass", "let an agent in from an account of this machine's that is its own: a file that account alone takes", "", "", {{"name"}, {"account", What::Word, "", false}}},
      {"prose-to", "who plain words go to", "", "", {{"name"}}},
      {"call-me", "another name for you", "", "", {{"name"}}},
      {"config", "what you can set, what is set and what is wrong in your config.txt; or all about one. With the name of an application, what can be set of that: `config garden`, `config garden open`", "", "", {{"option", What::Rest, "", false}}},
      {"config open", "your config.txt, to write in: every option is in it with its sentence. What you save counts at once", "", "", {}},
      {"config renew", "the same file made anew, when there are options that it does not have yet: what you set is in it, and the old one is kept", "", "", {}},
      {"theme", "how the terminal looks: `theme` alone lists what there is, `theme ember` tries one", "", "", {{"name", What::Rest, "", false}}},
      {"theme new", "begin a theme of your own from what you see now: a file with every colour and what it is for, which is opened. What you save is seen at once", "", "", {{"name", What::Rest}}},
      {"theme open", "open one of yours again, to write in", "", "", {{"name", What::Rest}}},
      {"share-log", "let someone else read your own log", "", "", {{"name"}}},
      {"log stop", "stop following a log", "", "", {}},
      {"show", "one thing whole, on a page over all else: `show letter 174`, `show last letter`, `show letters from ada`; alone, it says what it can show", "", "", {{"what", What::Rest, "", false}}},
      {"clear", "an empty screen", "", "", {}},
      {"quit", "close this window. WeaverOS runs on unseen, with your applications: `stop` ends all of that. `exit` and `close` are the same word", "", "", {}},
      {"quit now", "the same, and what still runs in its tabs ends", "", "", {}},
      {"alias", "a line of yours under a name of yours: `alias tidy = move garden back`. `alias` alone lists them, `alias tidy` shows one", "", "", {{"name = line", What::Rest, "", false}}},
      {"alias drop", "take one out again. Its line is said, so that it can be put back", "", "", {{"alias", What::Rest}}},
      {"face", "how the whole screen is split: `face` lists the ways, and `face reading`, `tall`, `deciding`, `quiet`, `plain` or `alone` takes one", "", "", {{"name", What::Word, "", false}}},
      {"keys", "every key and what it does; `keys open` opens the file in which you change them", "", "", {{"what", What::Word, "", false}}},
      {"help", "the words you need first; about one of them; or `help all` of them", "", "", {{"command", What::Word, "", false}}},
  };
  return all;
}

const Command* command_named(const std::string& word) {
  const auto& all = commands();
  const auto at = std::ranges::find(all, word, &Command::word);
  return at == all.end() ? nullptr : &*at;
}

std::string usage(const Command& c) {
  std::string out = c.word;
  for (const Wants& w : c.wants) {
    if (w.option == "--tag") continue; // for programs, which tell answers apart by it
    const std::string value = w.what == What::Flag ? "" : "<" + w.field + ">" + (w.what == What::Each ? "..." : "");
    std::string one = w.option.empty() ? value : w.option + (value.empty() ? "" : " " + value);
    out += " " + (w.must ? one : "[" + one + "]");
  }
  return out;
}

std::string as_json() {
  using zen::Kept;
  const auto kind_of = [](What what) { // a kind that is new here is a warning of the compiler's, and no crash
    switch (what) {
      case What::Word: return "word";
      case What::Rest: return "rest";
      case What::Each: return "each";
      case What::Path: return "path";
      case What::Place: return "place";
      case What::Number: return "number";
      case What::Flag: return "flag";
    }
    return "word";
  };
  Kept::List words;
  for (const Command& c : commands()) {
    Kept one(Kept::Map{});
    Kept::List parts;
    for (const Wants& w : c.wants) {
      if (w.option == "--tag") continue; // for programs, as in `usage`
      Kept part(Kept::Map{});
      part["name"] = w.field, part["kind"] = kind_of(w.what), part["given"] = w.given, part["must"] = w.must, part["option"] = w.option;
      parts.push_back(std::move(part));
    }
    one["word"] = c.word, one["help"] = c.help, one["usage"] = usage(c), one["asks_session"] = !c.shape.empty(), one["parts"] = Kept(std::move(parts));
    words.push_back(std::move(one));
  }
  return Kept(std::move(words)).to_text();
}

std::string as_typed(const loom::Cell& c) {
  switch (c.kind()) {
  case loom::Kind::Int: return std::to_string(c.as_int());
  case loom::Kind::Float: {
    std::string s = std::format("{}", c.as_float());
    return s.find_first_of(".en") == std::string::npos ? s + ".0" : s;
  }
  case loom::Kind::Bool: return c.as_bool() ? "true" : "false";
  case loom::Kind::Text: {
    const std::string& s = c.as_text();
    const bool plain = !s.empty() && s.find_first_of(" \t\n\"$=") == std::string::npos && s != "true" && s != "false" &&
                       !std::isdigit(std::uint8_t(s[0])) && s[0] != '-';
    return plain ? s : "\"" + s + "\"";
  }
  case loom::Kind::Bytes: return std::format("({} bytes)", c.as_bytes().size());
  case loom::Kind::List: {
    std::string out = "[";
    for (const loom::Cell& each : c.as_list()) out += (out.size() > 1 ? " " : "") + as_typed(each);
    return out + "]";
  }
  default: {
    const loom::Value& v = *c.as_message();
    std::string out = v.schema().name() + "{";
    for (std::size_t i = 0; i < v.field_count(); ++i)
      if (const loom::Cell* each = v.at(i)) out += (out.back() == '{' ? "" : " ") + v.schema().fields()[i].name + "=" + as_typed(*each);
    return out + "}";
  }
  }
}

std::vector<std::string> shown(const loom::Value& v) {
  // A Result's words are what it is for.
  if (v.schema().name() == "zen.Result") return lines_of(text(v, "value"));
  Lines out{v.schema().name()};
  for (std::size_t i = 0; i < v.field_count(); ++i) {
    const loom::Cell* c = v.at(i);
    const std::string& name = v.schema().fields()[i].name;
    if (!c) continue;
    if (c->is(loom::Kind::List) && !c->as_list().empty()) {
      out.push_back("  " + name + ":");
      for (const loom::Cell& each : c->as_list()) out.push_back("    " + as_typed(each));
    } else {
      Lines words = c->is(loom::Kind::Text) ? lines_of(c->as_text()) : Lines{as_typed(*c)};
      words.front() = "  " + name + ": " + words.front();
      out.insert(out.end(), words.begin(), words.end());
    }
  }
  return out;
}

} // namespace terminal
