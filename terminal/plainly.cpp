#include "line.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <set>

namespace terminal {

namespace {

/// The message of a line, asked for its values one by one. What was asked for is said by the sentence.
class Saying {
public:
  explicit Saying(const Resolved& r) : _r(r) {}
  bool given(const char* name) const { return !raw(name).empty() && std::ranges::find(_r.left, name) == _r.left.end(); }
  bool is(const char* name) { // whether it is so is said by the sentence either way
    const loom::Cell* c = _r.message->get(name);
    return _said.insert(name), c && c->is(loom::Kind::Bool) && c->as_bool();
  }
  std::string of(const char* name) {
    const loom::Cell* c = _r.message->get(name);
    if (_said.insert(name); !c) return {};
    if (c->is(loom::Kind::List)) return joined(*c);
    const std::string plain = raw(name); // in quotes only where one would not see else where it ends
    return !plain.empty() && plain.find_first_of(" \t\n\"") == std::string::npos ? plain : as_typed(*c);
  }
  /// What stands at the end of a sentence, as it is: nobody takes it for the sentence's own words there.
  std::string words(const char* name) { return _said.insert(name), raw(name); }
  std::string raw(const char* name) const {
    const loom::Cell* c = _r.message->get(name);
    return !c ? std::string{} : c->is(loom::Kind::Text) ? c->as_text() : as_typed(*c);
  }
  /// What goes along and was not asked for.
  std::string rest() const {
    std::string out;
    const loom::Value& v = *_r.message;
    for (std::size_t i = 0; i < v.field_count(); ++i) {
      const std::string& name = v.schema().fields()[i].name;
      const auto by_the_word = [&](const auto& each) { return each.first == name; };
      if (_said.contains(name) || std::ranges::find(_r.left, name) != _r.left.end() || (_r.command && std::ranges::any_of(_r.command->fixed, by_the_word))) continue;
      if (const loom::Cell* c = v.at(i); c && as_typed(*c) != "\"\"" && as_typed(*c) != "false") out += ", " + name + "=" + as_typed(*c);
    }
    return out;
  }
  bool installed() const { return _r.installed; }

private:
  static std::string joined(const loom::Cell& list) {
    std::string out;
    for (const loom::Cell& each : list.as_list()) out += (out.empty() ? "" : ", ") + as_typed(each);
    return out;
  }
  const Resolved& _r;
  std::set<std::string> _said;
};

constexpr const char* looks = "changes nothing";
std::string log_of(Saying& s) {
  const std::string of = s.words("of");
  return of.empty() ? "the shared log" : of == "root" ? "root's log" : of + "'s own log";
}
std::string because(Saying& s) { return s.given("why") ? ": " + s.words("why") : ""; }

Row closes(Saying& s) {
  const std::string name = s.of("name");
  return {"closes " + name + "; what it keeps is saved first", (s.installed() ? "`launch " + name + "`" : std::string("`load`")) + " opens it again, with all of that"};
}
Row lists_approvals(Saying&) { return {"shows what waits for your yes, and what you decided", looks}; }

/// What comes of each word that asks the session, and then how it is taken back, or that it only looks.
const std::map<std::string, std::function<Row(Saying&)>>& sentences() {
  static const std::map<std::string, std::function<Row(Saying&)>> all{
      {"status", [](Saying&) { return Row{"shows what is open, whether something is in trouble, and who is here", looks}; }},
      {"load", [](Saying& s) {
         const std::string name = s.of("name");
         return Row{"opens " + name + " from " + s.of("path") + (s.given("assets") ? ", with the pictures and sounds in " + s.of("assets") : "") + (s.is("watch") ? ", and takes each newer build of it by itself" : ""),
                    (s.words("path").ends_with(".wasm") ? "it is boxed, so nobody asks you; `close " : "it has no box, so a build that is new asks you before it runs; `close ") + name + "` closes it"};
       }},
      {"apps", [](Saying& s) { return Row{s.given("name") ? "shows all about " + s.of("name") : "lists your applications, and those you could have", looks}; }},
      {"get", [](Saying& s) {
         return s.given("name") ? Row{"fetches " + s.of("name") + " from GitHub, and puts it in", "you are asked before one that is new here runs"} : Row{"asks GitHub whether there is a newer one of what you have", looks};
       }},
      {"take", [](Saying& s) { return Row{"puts in the application that is in " + s.of("path"), "you are asked before one that is new here runs; `drop` takes it out again"}; }},
      {"launch", [](Saying& s) {
         const std::string name = s.of("name");
         return Row{"opens " + name + ", or shows its window again", "`close " + name + "` closes it"};
       }},
      {"close", closes},
      {"unload", closes},
      {"back", [](Saying& s) {
         const std::string name = s.of("name"), goes = "goes back to the version of " + name + " before this one";
         return s.is("as_it_was") ? Row{goes + ", and to what it kept then", "what was done in it since is set aside; the same line once more brings that back"}
                                  : Row{goes + ", with what it keeps now", "nobody asks you about one that you had allowed; `back " + name + "` once more returns to this one"};
       }},
      {"trust", [](Saying& s) {
         const std::string name = s.of("name");
         return s.is("back") ? Row{"puts " + name + " back into its box, with what it keeps", "it can do less there, so nobody asks you"}
                             : Row{"lets " + name + " out of its box: it can do then whatever a program on this PC can", "WeaverOS asks you first; `trust " + name + " back` puts it into it again"};
       }},
      {"move", [](Saying& s) {
         const std::string name = s.of("name"), where = s.raw("to") == "back" ? (void)s.of("to"), std::string("back to where it was") : "to " + s.of("to");
         if (!s.is("now")) return Row{"shows what moving the folder of " + name + " " + where + " would do", "nothing is done until `now` stands at the end"};
         return Row{"moves the folder of " + name + " " + where + ", while it is open", s.raw("to") == "back" ? "" : "`move " + name + " back` is the way back"};
       }},
      {"live", [](Saying& s) {
         if (!s.given("name")) return Row{"lists all that was changed live, in any application", looks};
         const std::string name = s.of("name");
         const std::string sure = s.is("sure") ? ", also where that could take the session down" : "";
         if (s.given("path")) {
           const std::string path = s.of("path");
           return Row{"makes " + path + " of " + name + " " + s.of("to") + ", while it runs" + sure, "`live " + name + " back` takes it back"};
         }
         const std::string which = s.is("all") ? "all that was changed live in " + name : s.given("n") ? "the change with the number " + s.of("n") + " in " + name : "the last live change in " + name;
         return s.is("keep") ? Row{"lets " + which + " stand" + sure, ""} : Row{"takes back " + which + sure, "`live " + name + "` shows what it keeps then"};
       }},
      {"open", [](Saying& s) { // with `keep` behind the name: all else that begins so asks the session nothing
         const std::string name = s.of("name");
         return Row{"makes the next version of " + name + " out of the text that it runs by now", "`back " + name + "` returns to the one before"};
       }},
      {"drop", [](Saying& s) {
         const std::string takes = "takes " + s.of("name") + " out";
         const bool keep = s.is("keep"), gone = s.is("delete_kept");
         if (gone && !keep) return Row{takes + ", and deletes what it kept", "nobody brings that back"};
         if (keep && !gone) return Row{takes + "; what it kept stays here, and it goes on with that when it is put in again", ""};
         if (keep) return Row{takes + ", but what it kept can only stay or go: `--keep` or `--delete-kept`", ""};
         return Row{takes + "; if it kept something, nothing is done yet and you choose", "`--keep` leaves that here, `--delete-kept` deletes it for good"};
       }},
      {"reload", [](Saying& s) { return Row{"puts the newer build under " + s.of("name") + " while it runs" + (s.given("path") ? ", from " + s.of("path") : ""), "what it keeps goes on"}; }},
      {"load-weave", [](Saying& s) {
         const std::string name = s.of("name");
         return Row{"loads " + name + " from " + s.of("path") + ", with no window, at the role " + s.of("role") + (s.is("watch") ? ", and takes each newer build of it by itself" : ""), "`unload-weave " + name + "` takes it out"};
       }},
      {"unload-weave", [](Saying& s) { return Row{"takes " + s.of("name") + " out; what it keeps is saved first", "`load-weave` brings it again"}; }},
      {"do", [](Saying& s) { return Row{"does in " + s.of("piece") + ", as hands would: " + s.of("doing"), ""}; }},
      {"drive", [](Saying& s) {
         const std::string piece = s.of("piece"), what = s.words("what");
         if (what == "pause") return Row{"holds " + piece + " still", "`drive " + piece + " play` lets it go on"};
         if (what == "play") return Row{"lets " + piece + " go on", "`drive " + piece + " pause` holds it still"};
         if (what == "again") return Row{"begins " + piece + " anew, from its start", ""};
         if (what == "show") return Row{"shows the window of " + piece + " again", ""};
         if (what == "put-away") return Row{"puts the window of " + piece + " out of sight; it stands still until then", "`drive " + piece + " show` brings it back"};
         if (what == "step") return Row{"lets " + piece + " take one step, and holds it still", "`drive " + piece + " play` lets it go on"};
         return Row{"there is only pause, play, again, show and step, and no `" + what + "`, for " + piece, ""};
       }},
      {"picture", [](Saying& s) { return Row{"takes a picture of the window of " + s.of("piece") + ", and says where it is", looks}; }},
      {"read", [](Saying& s) { return Row{"reads the words on the window of " + s.of("piece"), looks}; }},
      {"notes", [](Saying& s) { return Row{"shows what " + (s.given("piece") ? s.of("piece") : std::string("every application, and the session,")) + " said" + (s.given("since") ? ", after number " + s.of("since") : ""), looks}; }},
      {"keep", [](Saying&) { return Row{"saves what every application keeps, now", "all of them go on"}; }},
      {"post", [](Saying& s) { return Row{"goes to " + s.words("to") + " as a letter" + (s.given("about") ? ", about " + s.of("about") : "") + ": " + s.words("text"), "nobody can call it back"}; }},
      {"mail", [](Saying& s) { return Row{std::string("shows the letters that you may read") + (s.given("about") ? ", about " + s.of("about") : "") + (s.given("since") ? ", after number " + s.of("since") : ""), looks}; }},
      {"alerts", [](Saying&) { return Row{"shows the letters that call somebody, for you and from you, each with when it was seen", looks}; }},
      {"store-put", [](Saying& s) { return Row{"keeps under " + s.of("key") + " in your own private space" + (s.given("shape") ? ", as " + s.of("shape") : "") + ": " + s.words("value"), "what stood there before is gone"}; }},
      {"store-get", [](Saying& s) { return Row{"shows what your own private space keeps under " + s.of("key"), looks}; }},
      {"store-keys", [](Saying& s) { return Row{"lists the keys of your own private space" + (s.given("prefix") ? " that begin with " + s.of("prefix") : ""), looks}; }},
      {"store-drop", [](Saying& s) { return Row{"takes " + s.of("key") + " out of your own private space, with what is kept under it", "nobody brings that back"}; }},
      {"who", [](Saying& s) { return Row{s.given("name") ? "shows who " + s.of("name") + " is, and what that one may say" : "shows who is here", looks}; }},
      {"log", [](Saying& s) { return Row{"shows the last " + s.of("most") + " rows of " + log_of(s), looks}; }},
      {"log find", [](Saying& s) { const std::string log = log_of(s); return Row{"shows what " + log + " says with this in it: " + s.words("words"), looks}; }},
      {"log show", [](Saying& s) { return Row{"shows row " + s.of("n") + " of " + log_of(s) + ", whole", looks}; }},
      {"log follow", [](Saying& s) { return Row{"shows what comes into " + log_of(s) + " from now on, as it comes", "`log stop` ends it"}; }},
      {"log note", [](Saying& s) { return Row{"writes into the shared log: " + s.words("words"), "every agent reads that"}; }},
      {"hold", [](Saying& s) {
         const std::string name = s.of("name");
         return Row{(small(name) == "all" ? std::string("turns every agent away") : "turns " + name + " away") + because(s), "until `lift " + name + "`"};
       }},
      {"lift", [](Saying& s) {
         const std::string name = s.of("name");
         return root_is_there ? Row{"asks that " + name + " is let in again, which only root may", "type `root`, and `lift " + name + "` there"} : Row{"lets " + name + " in again", "you say so in the session's own dialog"};
       }},
      {"presses", [](Saying& s) {
         const std::string how = s.words("how");
         if (how == "allow") return Row{"lets programs answer in the session's dialog from now on, as `xdotool` does", "`presses refuse` ends that"};
         if (how == "refuse") return Row{"takes no answer in the session's dialog that a program presses", "`presses allow` lets them"};
         return Row{"shows whether the session's dialog takes what a program presses in it" + (how.empty() ? "" : ": " + how), looks};
       }},
      {"root", [](Saying&) { return Row{"opens root's own red window over this one", "Windows asks you first"}; }},
      {"approvals", lists_approvals},
      {"approvals list", lists_approvals},
      {"approvals wait", [](Saying& s) { return Row{"says here when you have answered about " + s.of("name"), looks}; }},
      {"approvals seed-running", [](Saying& s) { return Row{"asks you to allow all that runs now" + because(s), "you answer in the session's own dialog"}; }},
      {"hand-over", [](Saying& s) { return Row{"puts a new core under the session while it runs, " + s.of("core") + because(s), "every application comes back in it, with what it keeps"}; }},
      {"shutdown", [](Saying& s) { return Row{"ends the session" + because(s), "its keeper starts it again, with what it had"}; }},
  };
  return all;
}

} // namespace

Row plainly(const Resolved& r) {
  Saying s(r);
  const auto say = sentences().find(r.command->word);
  // One that is new here, and has no sentence yet, has what the list says of it.
  Row out = say == sentences().end() ? Row{r.command->word, r.command->help} : say->second(s);
  // Behind the sentence and not behind the words that end it: they would read as if they were more of those.
  const std::string rest = s.rest();
  if (const std::size_t ends = out.does.find(": "); !rest.empty() && ends != std::string::npos) out.does.insert(ends, rest);
  else out.does += rest;
  return out;
}

} // namespace terminal
