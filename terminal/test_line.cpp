// What a line means: every command against the session's own shapes, prose exactly as it was typed,
// and each way a line can be wrong, which sends nothing.

#include "keys.hpp"
#include "line.hpp"
#include "line_words.hpp"

#include "../session/living.hpp"

#include <log.hpp>
#include <mail.hpp>
#include <store.hpp>
#include <zengine/rehearsal.hpp>

#include <map>

using namespace terminal;
using Kind = Resolved::Kind;

namespace {

#if defined(_WIN32)
constexpr const char* folder = "C:\\work";
#else
constexpr const char* folder = "/work";
#endif

/// A session as the line sees one: its shapes, and an answer or two that were kept.
struct Set {
  Aliases aliases;
  std::map<std::string, std::shared_ptr<const loom::Schema>> shapes;
  std::map<std::string, loom::Value> answers;
  Around around;
  Set() {
    using namespace living;
    know<msg::AskStatus, msg::Load, msg::Reload, msg::Unload, msg::LoadWeave, msg::UnloadWeave, msg::Do, msg::Drive, msg::TakePicture,
         msg::Read, msg::ReadNotes, msg::Keep, msg::HandOver, msg::Shutdown, mail::Post, mail::Take, mail::LookAlerts, store::Put, store::Get, store::Keys,
         store::Drop, msg::LookApprovals, msg::AskSeed, msg::AwaitApproval, msg::Who, msg::Hold, msg::Lift, msg::Presses, msg::OpenRoot, msg::Move, msg::KeepText, msg::LookLive, msg::ChangeLive, msg::EndLive, msg::GiveSettings, msg::LaySettings, msg::Take, msg::Get, msg::Launch, msg::Back, msg::Trust, msg::Drop, msg::LookApps, log::Look, log::Show, log::Write>();
    around.aliases = &aliases;
    around.standing = {true, "joshua", "", 7};
    around.prose_to = "vision";
    around.folder = folder;
    around.shape = [this](const std::string& n, std::uint32_t) {
      const auto at = shapes.find(n);
      return at == shapes.end() ? nullptr : at->second;
    };
    around.no_such_shape = [](const std::string& n, std::uint32_t) { return n == "no.Such"; };
    around.answer = [this](const std::string& label) {
      const auto at = answers.find(label);
      return at == answers.end() ? nullptr : &at->second;
    };
  }
  template <class... T>
  void know() { ((shapes[T::zen_name] = loom::schema_of<T>()), ...); }
  Resolved operator()(const std::string& line) { return resolve(line, around); }
  std::string row(const std::string& line) {
    const Row r = row_of((*this)(line));
    return r.does + (r.faint.empty() ? "" : " | " + r.faint);
  }
  /// The message that it is, as `send` and `ask` would write it.
  std::string spoken(const std::string& line) {
    const Row r = as_spoken((*this)(line));
    return r.does + (r.faint.empty() ? "" : " | " + r.faint);
  }
  /// The words of the letter this line sends, or why it sends none.
  std::string letter(const std::string& line) {
    const Resolved r = (*this)(line);
    if (r.kind != Kind::Ask || !r.prose) return "(no letter: " + row(line) + ")";
    return r.message->get("to")->as_text() + ": " + r.message->get("text")->as_text();
  }
  bool sends_nothing(const std::string& line) {
    const Resolved r = (*this)(line);
    return !r.acts() && !r.message;
  }
};

} // namespace

ZEN_TEST("every command that asks the session fits the shape the session has") {
  Set s;
  for (const Command& c : commands()) {
    if (c.shape.empty() || (c.word == "root" && !root_is_there)) continue;
    std::string line = c.word;
    for (const Wants& w : c.wants)
      if (w.option.empty()) line += w.what == Wants::What::Path ? " a.dll" : w.what == Wants::What::Number ? " 7" : " words";
    const Resolved r = s(line);
    ZEN_CHECK_SAME(c.word + ": " + r.wrong, c.word + ": ");
    ZEN_CHECK(r.kind == Kind::Ask && r.message && r.to.role == c.role && r.session == 7);
    if (r.message) ZEN_CHECK_SAME(r.message->schema().name(), c.shape);
  }
}

ZEN_TEST("the row says what comes of a word that asks the session, and how it is taken back, or that it only looks") {
  Set s;
  s.around.installed = [](const std::string& name) { return name == "garden"; };
  const std::string made = std::string(folder) + char(std::filesystem::path::preferred_separator) + "a.dll", boxed = made.substr(0, made.size() - 3) + "wasm";
  const std::pair<std::string, std::string> all[] = {
      {"status", "shows what is open, whether something is in trouble, and who is here | changes nothing"},
      {"drop garden", "takes garden out; if it kept something, nothing is done yet and you choose | `--keep` leaves that here, `--delete-kept` deletes it for good"},
      {"drop garden --delete-kept", "takes garden out, and deletes what it kept | nobody brings that back"},
      {"drop garden --keep", "takes garden out; what it kept stays here, and it goes on with that when it is put in again"},
      {"close garden", "closes garden; what it keeps is saved first | `launch garden` opens it again, with all of that"},
      {"close pong", "closes pong; what it keeps is saved first | `load` opens it again, with all of that"}, // nobody put it in
      {"launch garden", "opens garden, or shows its window again | `close garden` closes it"},
      {"load pong a.dll --watch", "opens pong from " + made + ", and takes each newer build of it by itself | it has no box, so a build that is new asks you before it runs; `close pong` closes it"},
      {"load pong a.wasm", "opens pong from " + boxed + " | it is boxed, so nobody asks you; `close pong` closes it"},
      {"get garden", "fetches garden from GitHub, and puts it in | you are asked before one that is new here runs"},
      {"get", "asks GitHub whether there is a newer one of what you have | changes nothing"},
      {"back garden", "goes back to the version of garden before this one, with what it keeps now | nobody asks you about one that you had allowed; `back garden` once more returns to this one"},
      {"back garden --as-it-was", "goes back to the version of garden before this one, and to what it kept then | what was done in it since is set aside; the same line once more brings that back"},
      {"move garden back", "shows what moving the folder of garden back to where it was would do | nothing is done until `now` stands at the end"},
      {"move garden back now", "moves the folder of garden back to where it was, while it is open"},
      {"live garden watered 7", "makes watered of garden 7, while it runs | `live garden back` takes it back"},
      {"live garden back", "takes back the last live change in garden | `live garden` shows what it keeps then"},
      {"live garden keep 3", "lets the change with the number 3 in garden stand"},
      {"post ada,grace --about lamps the \"green\" one is up", "goes to ada,grace as a letter, about lamps: the \"green\" one is up | nobody can call it back"},
      {"log find --of me it broke", "shows what joshua's own log says with this in it: it broke | changes nothing"},
      {"hold ada it loops", "turns ada away: it loops | until `lift ada`"},
      {"do field press:Space \"type:some words\"", "does in field, as hands would: press:Space, \"type:some words\""},
      {"mail --tag 5 --about lamps", "shows the letters that you may read, about lamps, tag=5 | changes nothing"}, // what has no place in the sentence is said all the same
      {"alerts", "shows the letters that call somebody, for you and from you, each with when it was seen | changes nothing"},
      {"trust garden", "lets garden out of its box: it can do then whatever a program on this PC can | WeaverOS asks you first; `trust garden back` puts it into it again"},
      {"trust garden back", "puts garden back into its box, with what it keeps | it can do less there, so nobody asks you"},
      {"trust me, it works", "goes to vision as a letter: trust me, it works | nobody can call it back"},
      {"alerts would be nice, too", "goes to vision as a letter: alerts would be nice, too | nobody can call it back"},
      {"alert me when it is done", "goes to vision as a letter: alert me when it is done | nobody can call it back"},
      {"How is \"it\" going?", "goes to vision as a letter: How is \"it\" going? | nobody can call it back"}};
  for (const auto& [line, says] : all) ZEN_CHECK_SAME(line + ": " + s.row(line), line + ": " + says);
}

ZEN_TEST("every word that asks the session has a sentence, with each value in it that goes along") {
  Set s;
  for (const Command& c : commands()) {
    if (c.shape.empty() || (c.word == "root" && !root_is_there)) continue;
    std::string line = c.word;
    std::vector<std::string> values;
    int n = 700;
    const auto put = [&](const Wants& w) {
      if (w.what == Wants::What::Flag) return void(line += " " + w.option);
      values.push_back(w.what == Wants::What::Number ? std::to_string(++n) : "value-" + w.field);
      line += (w.option.empty() ? " " : " " + w.option + " ") + values.back();
    };
    for (const Wants& w : c.wants)
      if (!w.option.empty() && w.what != Wants::What::Flag) put(w); // before what is the rest of the line
    for (const Wants& w : c.wants)
      if (w.option.empty()) put(w);
    const std::string row = s.row(line);
    ZEN_CHECK_SAME(c.word + (row.contains('@') || row.contains("living.") || row.starts_with(c.word + " |") ? ": the machine's words: " + row : ""), c.word);
    for (const std::string& value : values) ZEN_CHECK_SAME(line + ": " + (row.contains(value) ? "all of it" : "without " + value + ": " + row), line + ": all of it");
  }
}

ZEN_TEST("a command is the message it is, with what was not given said apart") {
  Set s;
  ZEN_CHECK_SAME(s.spoken("status"), "ask @living.desk living.AskStatus");
#if defined(_WIN32)
  ZEN_CHECK_SAME(s.spoken("load counter build\\counter.dll"),
                 "ask @living.desk living.Load name=counter path=C:\\work\\build\\counter.dll | not given: assets, watch (false)");
  ZEN_CHECK_SAME(s.spoken("load counter C:/x/c.dll --watch"),
                 "ask @living.desk living.Load name=counter path=C:\\x\\c.dll watch=true | not given: assets");
#else
  ZEN_CHECK_SAME(s.spoken("load counter build/counter.so"), "ask @living.desk living.Load name=counter path=/work/build/counter.so | not given: assets, watch (false)");
  ZEN_CHECK_SAME(s.spoken("load counter /x/c.so --watch"), "ask @living.desk living.Load name=counter path=/x/c.so watch=true | not given: assets");
#endif
  ZEN_CHECK_SAME(s.spoken("do field press:Space \"type:some words\""), "ask @living.desk living.Do piece=field doing=[press:Space \"type:some words\"]");
  ZEN_CHECK_SAME(s.spoken("post ada,grace the \"green\" one  is up"),
                 "ask @living.mail living.mail.Post to=ada,grace text=\"the \"green\" one  is up\" | not given: about, tag (0)");
  ZEN_CHECK_SAME(s.spoken("notes --since 12"), "ask @living.desk living.ReadNotes since=12 | not given: piece");
  ZEN_CHECK_SAME(s.spoken("log"), "ask @living.log living.log.Look words=\"\" since=-1 | not given: of, most (30), tag (0)");
  ZEN_CHECK_SAME(s.spoken("log find it broke --of me"), "ask @living.log living.log.Look words=\"it broke --of me\" since=-1 most=100 | not given: of, tag (0)");
  ZEN_CHECK_SAME(s.spoken("log find --of me it broke"), "ask @living.log living.log.Look of=joshua words=\"it broke\" since=-1 most=100 | not given: tag (0)");
  ZEN_CHECK_SAME(s.spoken("log show 12"), "ask @living.log living.log.Show n=12 | not given: of, tag (0)");
  ZEN_CHECK_SAME(s.spoken("hold grace it loops"), "ask @living.desk living.Hold name=grace why=\"it loops\"");
  ZEN_CHECK_SAME(s.row("add grace"), "add grace | let someone into the session, by a name");
  ZEN_CHECK_SAME(s.row("run htop -d 5"), "runs in a tab: htop -d 5");
  ZEN_CHECK_SAME(s.row("open htop"), "opens in a window of its own: htop");
  ZEN_CHECK_SAME(s.row("push"), "runs in a tab: push");
  ZEN_CHECK_SAME(s.row("needs applications"), "runs in a tab: needs applications"); // it is told for what, where `push the branch` is a sentence
  ZEN_CHECK_SAME(s.row("commits --since yesterday"), "runs in a tab: commits --since yesterday");
  ZEN_CHECK_SAME(s.row("pulls"), "runs in a tab: pulls");
  ZEN_CHECK_SAME(s.row("commit"), "runs in a tab: commit");
  ZEN_CHECK_SAME(s.row("open push"), "opens in a window of its own: push");
}

ZEN_TEST("prose is one letter, every character as it was typed") {
  Set s;
  for (const char* words : {"Can you check \"blue\" and $r3.field?", "two  spaces   and a tab\tstay", "  so do these at the ends  ",
                            "caf\xc3\xa9, \xe6\x97\xa5\xe6\x9c\xac, \xf0\x9f\x98\x80", "a line\nstatus\nshutdown now\n",
                            "Read this for me, please", "Do you think so?", "why?", "no", "C:\\new\\table is where it is", "one \" quote",
                            "Shutdown is what I fear", "it says allow, y, yes and Enter", "push the branch when it is done", "commit it as one", "pulls the rope", "commits from outside wait"})
    ZEN_CHECK_SAME(s.letter(words), std::string("vision: ") + words);
  ZEN_CHECK_SAME(s.spoken("How is \"it\" going?"), "send @living.mail living.mail.Post to=vision text=How is \"it\" going? | not given: about, tag (0)");
  ZEN_CHECK_SAME(s.letter("> status"), "vision: status");
  ZEN_CHECK_SAME(s.letter(">status"), "vision: status");
  ZEN_CHECK_SAME(s.letter(as_prose("do it now")), "vision: do it now");
  ZEN_CHECK_SAME(s.letter(as_prose("  as it  stands ")), "vision:   as it  stands ");
}

ZEN_TEST("a line that is nearly a command is asked about, and goes nowhere") {
  Set s;
  s.aliases.add("logs = notes\n", "aliases.txt", false);
  for (const auto& [typed, right] : {std::pair{"staus", "status"}, {"stauts", "status"}, {"sttatus", "status"}, {"laod counter x.dll", "load counter x.dll"},
                                     {"Status", "status"}, {"shutdwon it is late", "shutdown it is late"}, {"rnu htop", "run htop"},
                                     {"lgos", "logs"}, {"psuh", "push"}, {"neds git", "needs git"}, {"snd @living.desk living.Keep", "send @living.desk living.Keep"}}) {
    const Resolved r = s(typed);
    ZEN_CHECK_SAME(r.right, right);
    ZEN_CHECK(r.kind == Kind::Near && s.sends_nothing(typed));
  }
}

ZEN_TEST("a word of every day is no slip of a command, and what begins with it is a letter") {
  Set s;
  for (const char* words : {"make the letters larger", "give me the last three", "there is a hole in it", "these are fine", "list what you did today", "more of that, please", "need a break", "like this one", "love it", "most of it works",
                            "mend the lamp first", "left of the line, please", "real progress, thanks", "ready when you are", "told you so", "clean this up", "pull the line down", "make"})
    ZEN_CHECK_SAME(s.letter(words), std::string("vision: ") + words);
}

ZEN_TEST("a window that is older than WeaverOS is by now sends no word that it does not know: the newer one may") {
  Set s;
  ZEN_CHECK_SAME(s.letter("frobnicate"), std::string("vision: frobnicate"));
  s.around.older = true;
  ZEN_CHECK_SAME(s.row("frobnicate"), "'frobnicate' is no word in this window, which is older than WeaverOS is by now; the newer one may know it | restart");
  ZEN_CHECK(s("frobnicate").kind == Kind::Near && s.sends_nothing("frobnicate"));
  for (const char* words : {"yes", "no", "thanks", "ok", "why", "why?", "frobnicate the lamp", "Frobnicate", "make"}) ZEN_CHECK_SAME(s.letter(words), std::string("vision: ") + words);
  ZEN_CHECK_SAME(s.letter("> frobnicate"), std::string("vision: frobnicate"));
}

ZEN_TEST("a line for a shell is no letter, and one with > before it is") {
  Set s;
  const std::string there = as_on_linux ? "your shell" : "PowerShell";
  ZEN_CHECK_SAME(s.row(" git status "), "that is for a shell, as `shell git status`: types it in " + there + ", in a tab, and does not enter it | with > before it, it is a letter");
  ZEN_CHECK(s("git status").kind == Kind::Local && s("git status").command->word == "shell" && s("git status").given.front() == "git status" && !same(s("git status"), s("git stash")));
  ZEN_CHECK_SAME(s.letter("> git status"), std::string("vision: git status"));
  ZEN_CHECK_SAME(s.letter("ls\ndir"), std::string("vision: ls\ndir"));
  ZEN_CHECK_SAME(s.letter("terraform plan"), std::string("vision: terraform plan"));
  s.around.program = [](const std::string& name) { return name == "terraform"; };
  ZEN_CHECK(s("terraform plan").guessed && !s("terraform is slow").guessed);
  s.around.standing = {false, "joshua", "no session is up here", 7};
  ZEN_CHECK(s("git status").acts()); // it needs none
  s.aliases.add("st = git status\n", "aliases.txt", false);
  ZEN_CHECK(s("st").kind == Kind::Wrong);
}

ZEN_TEST("a command that is not whole sends nothing, and never becomes prose") {
  Set s;
  for (const auto& [typed, wrong] : {std::pair{"load", "'load' wants a name"}, {"load counter", "'load' wants a path"},
                                     {"load a b c", "'load' has no place for 'c'"}, {"load a b --wach", "'load' has no --wach"},
                                     {"notes --since soon", "'soon' is no whole number, which since is"}, {"notes --since", "--since wants a since after it"},
                                     {"post ada", "'post' wants a text"}, {"post ada \"not closed", "a quote is opened and not closed"},
                                     {"status\nshutdown now", "a command is one line, and this is more"},
                                     {"run", "'run' wants a program"}, {">  ", "there are no words after the >"}}) {
    ZEN_CHECK_SAME(s(typed).wrong, wrong);
    ZEN_CHECK(s.sends_nothing(typed));
  }
  ZEN_CHECK(!s("do you think it is right?").prose); // a command all the same, and it says what it does
  ZEN_CHECK(s("").kind == Kind::Nothing && s(" \n ").kind == Kind::Nothing);
}

ZEN_TEST("send and ask are Loom's own grammar, and say what is still wanted") {
  Set s;
  loom::Value kept(loom::schema_of<living::msg::Unload>());
  kept.set("name", loom::Cell::text("counter"));
  s.answers.emplace("r3", kept);
  ZEN_CHECK_SAME(s.row("send @living.desk living.Keep"), "send @living.desk living.Keep");
  ZEN_CHECK_SAME(s.spoken("ask @living.desk living.Unload name=$r3.name"), "ask @living.desk living.Unload name=counter");
  ZEN_CHECK_SAME(s.row("ask #12 living.Unload v1 counter"), "ask #12 living.Unload name=counter");
  ZEN_CHECK_SAME(s.row("send * living.Keep"), "send * living.Keep");
  ZEN_CHECK(s("send @living.desk living.Keep").kind == Kind::Send && s("ask @living.desk living.Keep").kind == Kind::Ask);
  const Resolved r = s("ask @living.mail living.mail.Post to=ada");
  ZEN_CHECK_SAME(r.wrong, "living.mail.Post still wants about (Text), text (Text), tag (Int)");
  ZEN_CHECK_SAME(r.right, "ask @living.mail living.mail.Post to=ada about= text= tag=");
  for (const char* typed : {"send", "send desk living.Keep", "send @living.desk", "send @living.desk no.Such", "ask @living.desk living.Unload name=$r9.name",
                            "ask @living.desk living.Unload name=$r3.nothing", "ask @living.desk living.Unload wrong=1", "ask * living.Keep",
                            "ask @living.desk living.Unload name=\"a"})
    ZEN_CHECK(s.sends_nothing(typed) && s(typed).kind == Kind::Wrong && !s(typed).wrong.empty());
  ZEN_CHECK(s("send @living.desk not.Known").kind == Kind::Waiting); // it was asked for
}

ZEN_TEST("an alias comes down to what it is in the end, with or without words of its own") {
  Set s;
  s.aliases.add("# mine\n"
                "ls = status\n"
                "how is the session = ls\n"
                "trace {id} = notes --since {id}\n"
                "tell {who} {words...} = post {who} {words...}\n"
                "type {words...} into = do field \"type:{words...}\"\n"
                "write {words...} = do field \"type:{words...}\"\n"
                "kt {rest...} = run launch tail {rest...}\n"
                "Morning = > Good morning, \"Vision\"\n"
                "note {words...} = > Note: {words...}\n"
                "key Ctrl+L = clear\n",
                "aliases.txt", false);
  ZEN_CHECK_SAME(s.spoken("ls"), "ask @living.desk living.AskStatus");
  ZEN_CHECK_SAME(s.spoken("How is the session?"), "ask @living.desk living.AskStatus");
  ZEN_CHECK_SAME(s.spoken("trace 42"), "ask @living.desk living.ReadNotes since=42 | not given: piece");
  ZEN_CHECK_SAME(s.spoken("tell ada is it \"up\"?"), "ask @living.mail living.mail.Post to=ada text=\"is it \"up\"?\" | not given: about, tag (0)");
  ZEN_CHECK_SAME(s.spoken("write some words"), "ask @living.desk living.Do piece=field doing=[\"type:some words\"]");
  ZEN_CHECK_SAME(s.row("kt"), "runs in a tab: launch tail");
  ZEN_CHECK_SAME(s.row("kt 2 --raw"), "runs in a tab: launch tail 2 --raw");
  ZEN_CHECK_SAME(s.letter("morning"), "vision: Good morning, \"Vision\"");
  ZEN_CHECK_SAME(s.letter("note a \"quoted\" word and $r1.x"), "vision: Note: a \"quoted\" word and $r1.x");
  ZEN_CHECK_SAME(s("write a \" quote").wrong, "a quote cannot go through 'write {words...}'");
  ZEN_CHECK(s.aliases.for_key("ctrl+l") && s.aliases.for_key("ctrl+l")->line == "clear");
  ZEN_CHECK_SAME(s.aliases.complaints().size(), std::size_t(1)); // {words...} in the middle
}

ZEN_TEST("aliases that go round, end in nothing or are claimed twice do nothing") {
  Set s;
  s.aliases.add("a one = b one\nb one = a one\nme = me\ndeep = nothing at all\ntwice {x} = status\n", "mine.txt", false);
  s.aliases.add("twice {y} = keep\nstatus = shutdown now\nsend it = keep\n", "tool.txt", true);
  ZEN_CHECK_SAME(s("a one").wrong, "these aliases go round and end in nothing: a one, then b one, then a one");
  ZEN_CHECK_SAME(s("me").wrong, "these aliases go round and end in nothing: me, then me");
  ZEN_CHECK_SAME(s("deep").wrong, "'deep' comes down to 'nothing at all', which is no command");
  ZEN_CHECK_SAME(s("twice 1").wrong, "'twice {x}' is an alias of mine.txt and of tool.txt: one of them has to go");
  for (const char* typed : {"a one", "me", "deep", "twice 1"}) ZEN_CHECK(s.sends_nothing(typed));
  ZEN_CHECK_SAME(s.spoken("status"), "ask @living.desk living.AskStatus"); // a tool cannot take a command's word
  ZEN_CHECK_SAME(s.aliases.complaints().size(), std::size_t(2));
}

ZEN_TEST("what Enter would do is the same only while everything it leans on is") {
  Set s;
  loom::Value kept(loom::schema_of<living::msg::Unload>());
  kept.set("name", loom::Cell::text("one"));
  s.answers.emplace("r1", kept);
  s.aliases.add("go = status\n", "aliases.txt", false);
  const std::string by_answer = "ask @living.desk living.Unload name=$r1.name";
  const Resolved alias = s("go"), answer = s(by_answer), prose = s("Hello there");
  ZEN_CHECK(same(alias, s("go")) && same(answer, s(by_answer)) && same(prose, s("Hello there")));
  kept.set("name", loom::Cell::text("two"));
  s.answers.insert_or_assign("r1", kept);
  ZEN_CHECK(!same(answer, s(by_answer)));
  s.aliases = {};
  s.aliases.add("go = shutdown now\n", "aliases.txt", false);
  ZEN_CHECK(!same(alias, s("go")));
  s.around.prose_to = "ada";
  ZEN_CHECK(!same(prose, s("Hello there")));
  s.around.prose_to = "vision", s.around.standing.session = 8;
  ZEN_CHECK(!same(prose, s("Hello there"))); // another session, though all else is alike
}

ZEN_TEST("with no session, or nobody to write to, a line says so and goes nowhere") {
  Set s;
  s.around.prose_to.clear();
  ZEN_CHECK_SAME(s.row("what can I do here?"), "a sentence goes to an agent of yours, and none is chosen yet. Once one is let in, by `add <name>`, this chooses it: | prose-to <name>");
  ZEN_CHECK_SAME(s.row("bigger"), "WeaverOS does not know this word. To see those it knows, type: | help");
  s.around.prose_to = "vision", s.around.prose_wrong = "no vision is let in here", s.around.prose_right = "add vision";
  ZEN_CHECK_SAME(s.row("Hello there"), "no vision is let in here | add vision");
  ZEN_CHECK(s.sends_nothing("Hello there") && s("status").acts());
  s.around.prose_wrong.clear();
  s.around.prose_to = "vision";
  s.around.standing = {false, "joshua", "no session is up here", 7};
  for (const char* typed : {"status", "Hello there", "send @living.desk living.Keep"}) {
    ZEN_CHECK_SAME(s(typed).wrong, "no session is up here");
    ZEN_CHECK(s.sends_nothing(typed));
  }
  ZEN_CHECK(s("start").kind == Kind::Local && s("restart").kind == Kind::Local); // what brings one up needs none
}

ZEN_TEST("words that could not arrive as they are typed are not sent") {
  Set s;
  ZEN_CHECK(s.sends_nothing("Not text: \xff\xfe") && s.sends_nothing("Too long: " + std::string(70'000, 'x')));
}

ZEN_TEST("what goes by several names elsewhere is one command here") {
  Set s;
  for (const char* word : {"quit", "exit", "close", "Exit", " close "}) {
    ZEN_CHECK_SAME(row_of(s(word)).does, std::string("quit"));
    ZEN_CHECK(s(word).kind == Kind::Local);
  }
  ZEN_CHECK_SAME(row_of(s("exit now")).does + ", " + row_of(s("cls")).does + ", " + row_of(s("?")).does, std::string("quit now, clear, help"));
  ZEN_CHECK_SAME(s.letter("close the door, please"), std::string("vision: close the door, please"));
  ZEN_CHECK_SAME(s.spoken("close garden"), std::string("ask @living.desk living.Unload name=garden")); // an application's name, and that is another word
  s.aliases.add("close = status\n", "aliases.txt", false);
  ZEN_CHECK_SAME(s(std::string("close")).command->word, std::string("status")); // one's own alias goes before
}

ZEN_TEST("applications have words of their own, and `open` stays the programs'") {
  Set s;
  s.around.find = [](const std::string& command) { return command == "htop" ? Found{std::filesystem::path("/bin/htop").native(), {}, {}} : Found{{}, "there is no program " + command, {}}; };
  s.around.installed = [](const std::string& name) { return name == "garden" || name == "htop"; };
  ZEN_CHECK_SAME(s.row("run garden"), std::string("'garden' is an application, and `run` is for text programs | launch garden"));
  ZEN_CHECK_SAME(s.row("open garden"), std::string("says where garden comes from: it is made of no text that could be opened | `launch garden` opens its window"));
  ZEN_CHECK_SAME(s.row("open garden keep"), std::string("'garden' is made of no text, so there is none to keep | open garden"));
  s.around.is_a_text = [](const std::string& name) { return name == "garden"; };
  ZEN_CHECK_SAME(s.row("open garden"), std::string("opens the text that garden is made of, in your editor, while it runs | what you change there counts at once; `open garden back` has it as it was"));
  s.around.table = true;
  ZEN_CHECK(s.row("open garden").starts_with("opens the text that garden is made of, on your table, while it runs") && s("open garden").given == (std::vector<std::string>{"garden", ""}));
  ZEN_CHECK_SAME(s.row("open garden keep"), std::string("makes the next version of garden out of the text that it runs by now | `back garden` returns to the one before"));
  ZEN_CHECK_SAME(s.spoken("open garden keep"), std::string("ask @living.desk living.KeepText name=garden"));
  ZEN_CHECK_SAME(s.row("open garden back"), std::string("gives garden the text back that it had when you opened it | what it has counted stays"));
  ZEN_CHECK_SAME(s.row("open garden gate"), std::string("after the name comes nothing more, or `keep`, or `back` | open garden"));
  ZEN_CHECK(s("open \"garden\"").kind == Kind::Wrong); // in quotes it is a program, and there is none
  ZEN_CHECK_SAME(s.row("open htop"), std::string("opens in a window of its own: /bin/htop")); // no application takes a program's place
  ZEN_CHECK_SAME(s.row("open field"), std::string("there is no program field"));
  const std::string zip = "\"" + std::string(folder) + char(std::filesystem::path::preferred_separator) + "my files.zip\"";
  ZEN_CHECK_SAME(s.spoken("take " + zip), "ask @living.desk living.Take path=" + zip);
  ZEN_CHECK_SAME(s.spoken("drop garden --delete-kept"), std::string("ask @living.desk living.Drop name=garden delete_kept=true | not given: keep (false)"));
  ZEN_CHECK_SAME(s.spoken("get garden"), std::string("ask @living.desk living.Get name=garden"));
  ZEN_CHECK_SAME(s.spoken("get"), std::string("ask @living.desk living.Get | not given: name"));
#if defined(_WIN32)
  ZEN_CHECK_SAME(s.spoken("move garden things"), std::string("ask @living.desk living.Move name=garden to=C:\\work\\things | not given: now (false)"));
  ZEN_CHECK_SAME(s.spoken("move garden \"D:\\my things\" now"), std::string("ask @living.desk living.Move name=garden to=\"D:\\my things\" now=true"));
#endif
  ZEN_CHECK_SAME(s.spoken("move garden back now"), std::string("ask @living.desk living.Move name=garden to=back now=true"));
  ZEN_CHECK(s("move garden now").kind == Kind::Wrong);
  ZEN_CHECK_SAME(s.spoken("back garden"), std::string("ask @living.desk living.Back name=garden | not given: as_it_was (false)"));
  ZEN_CHECK_SAME(s("drop the idea").wrong, std::string("'drop' has no place for 'idea'"));
}

ZEN_TEST("who knows other words for applications is told the ones here, and writes no letter by that") {
  Set s;
  s.around.find = [](const std::string& command) { return Found{{}, "there is no program " + command, {}}; };
  s.around.installed = [](const std::string& name) { return name == "garden"; };
  s.around.offered = [](const std::string& name) { return name == "field"; };
  const auto meant = [&](const char* line) { return s(line).kind == Resolved::Kind::Near || s(line).kind == Resolved::Kind::Wrong ? s(line).right : "sent"; };
  for (const auto& [line, right] : {std::pair{"uninstall garden", "drop garden"}, {"Remove garden", "drop garden"}, {"delete garden", "drop garden"}, {"stop garden", "close garden"}, {"kill garden", "close garden"},
                                   {"start garden", "launch garden"}, {"run garden", "launch garden"}, {"undo garden", "back garden"}, {"update garden", "get garden"}, {"install field", "get field"}, {"download https://github.com/ada/x", "get https://github.com/ada/x"}, {"list", "apps"},
                                   {"install C:\\my files\\garden.zip", "take \"C:\\my files\\garden.zip\""}, {"C:\\my files\\garden.zip", "take \"C:\\my files\\garden.zip\""},
                                   {"\"C:\\my files\\garden.zip\"", "take \"C:\\my files\\garden.zip\""}, {"take C:\\my files\\garden.zip", "take \"C:\\my files\\garden.zip\""},
                                   {"take 'C:\\garden.zip'", "take \"C:\\garden.zip\""}, {"take \xe2\x80\x9c" "C:\\garden.zip\xe2\x80\x9d", "take \"C:\\garden.zip\""}})
    ZEN_CHECK_SAME(std::string(line) + ": " + meant(line), std::string(line) + ": " + right);
  // What is said to somebody stays so, and what has another meaning keeps it.
  for (const char* line : {"remove the second row", "delete field", "install it when you are done", "show me the garden", "I put it into garden.zip", "install windows", "add field"}) ZEN_CHECK_SAME(std::string(line) + ": " + meant(line), std::string(line) + ": sent");
  for (const char* line : {"uninstall garden", "stop garden", "take C:\\my files\\garden.zip"}) ZEN_CHECK(s(line).kind == Resolved::Kind::Near); // so Tab puts it in, and it may still go as a letter
  const std::string bare = std::string(folder) + char(std::filesystem::path::preferred_separator) + "garden.zip"; // with no space in it, and no quotes
  ZEN_CHECK_SAME(s.spoken("take " + bare), "ask @living.desk living.Take path=" + bare);
  ZEN_CHECK_SAME(s.spoken("take https://example.org/garden.zip"), std::string("ask @living.desk living.Take path=https://example.org/garden.zip"));
}

ZEN_TEST("a line for a shell goes there as it is, quotes and all, and is not looked into") {
  Set s;
  const std::string where = as_on_linux ? "types it in your shell, in a tab, and does not enter it | Enter there runs it, as you" : "types it in PowerShell, in a tab, and does not enter it | Enter there runs it, as you";
  for (const char* line : {"git commit -m \"one", "echo 'a' | sort > x.txt", "$x = 3; shutdown now"}) {
    ZEN_CHECK_SAME(s.row("shell " + std::string(line)), where);
    ZEN_CHECK_SAME(s("shell " + std::string(line)).given.front(), std::string(line));
  }
  ZEN_CHECK_SAME(s.row("shell"), std::string("opens a shell in a tab"));
}

ZEN_TEST("root is opened by its own word alone") {
  Set s;
  s.aliases.add("admin = root\n", "aliases.txt", false);
  if (root_is_there) {
    ZEN_CHECK(s("root").kind == Kind::Ask && s.row("root").find("Windows asks you first") != std::string::npos);
    ZEN_CHECK_SAME(s.row("admin"), std::string("root is opened by its own word, and never by an alias | root"));
  } else {
    ZEN_CHECK(s("root").kind == Kind::Wrong && s.row("root").starts_with("there is no root on Linux yet"));
  }
  ZEN_CHECK(!s("admin").acts());
}

ZEN_TEST("show has what it knows, and leaves a sentence alone") {
  Set s;
  ZEN_CHECK(s("show letter 174").kind == Kind::Local && s("show letter 174").given == std::vector<std::string>{"letter 174"});
  ZEN_CHECK_SAME(row_of(s("show letter 174")).does, std::string("shows letter 174 whole, with the ones before and after it in its talk"));
  ZEN_CHECK(s("show").kind == Kind::Local && s("show me the last letter").kind == Kind::Local);
  ZEN_CHECK(s("show leter 174").kind == Kind::Near && s("show leter 174").right == "show letter 174");
  for (const char* words : {"show me what you did", "show letter 174 to ada", "Show me the way", "show the ropes to whoever is new"}) ZEN_CHECK(s(words).prose);
  s.around.standing = {false, "joshua", "no session is up here", 0};
  ZEN_CHECK(s("show letter 174").kind == Kind::Wrong && s("show").kind == Kind::Local); // it is the session that has the letters
}

ZEN_TEST("live looks, changes, takes back and keeps") {
  Set s;
  ZEN_CHECK(s("live garden").kind == Kind::Local && s("live garden").given == std::vector<std::string>{"garden"});
  ZEN_CHECK_SAME(s.row("live garden"), std::string("shows what garden keeps, as it is now, in a place beside your line"));
  ZEN_CHECK(s("live").message && s("live").message->schema().name() == "living.LookLive");
  ZEN_CHECK_SAME(s.spoken("live garden watered 7"), std::string("ask @living.desk living.ChangeLive name=garden path=watered to=\"7\" | not given: sure (false)"));
  ZEN_CHECK_SAME(s("live garden note two words, and more").message->get("to")->as_text(), std::string("two words, and more"));
  ZEN_CHECK_SAME(s("live garden \"under 0/note\" back").message->get("path")->as_text(), std::string("under 0/note"));
  ZEN_CHECK_SAME(s.spoken("live garden back"), std::string("ask @living.desk living.EndLive name=garden | not given: n (0), keep (false), sure (false), all (false)"));
  ZEN_CHECK_SAME(s.spoken("live garden back 3 --sure"), std::string("ask @living.desk living.EndLive name=garden n=3 sure=true | not given: keep (false), all (false)"));
  ZEN_CHECK_SAME(s.spoken("live garden keep --all"), std::string("ask @living.desk living.EndLive name=garden keep=true all=true | not given: n (0), sure (false)"));
  ZEN_CHECK_SAME(s.spoken("live garden give spring"), std::string("ask @living.desk living.GiveSettings name=garden as=spring | not given: only"));
  ZEN_CHECK_SAME(s("live garden give spring letters grass").message->get("only")->as_text(), std::string("letters grass"));
  ZEN_CHECK(s("live garden lay spring.txt").message && s("live garden lay spring.txt").message->schema().name() == "living.LaySettings" && s("live garden lay spring.txt").message->get("path")->as_text().ends_with("spring.txt"));
  ZEN_CHECK(s("live garden give").kind == Kind::Wrong && s("live garden lay").kind == Kind::Wrong);
  ZEN_CHECK(s("live garden watered").kind == Kind::Wrong && s("live garden back three").kind == Kind::Wrong && s.sends_nothing("live garden back 1 2"));
}

ZEN_TEST("completion offers what may stand there") {
  Set s;
  s.aliases.add("lights = status\n", "aliases.txt", false);
  There there{{"counter", "calendar", "ada"}, {"living.desk", "living.mail"}, {"living.Keep", "living.mail.Post"}, s.around.shape,
              [](const std::string& begun) { return std::vector<std::string>{begun + "lib.dll"}; }};
  const auto c = [&](const char* typed) { return completions(typed, s.aliases, there); };
  using V = std::vector<std::string>;
  ZEN_CHECK(c("sta") == (V{"start", "status"}) && c("li") == (V{"live", "lift", "lights"}) && c("live cal") == V{"calendar"} && c("live calendar ") == (V{"lay", "back", "keep", "give"}) && c("open cal") == V{"calendar"} && c("open calendar ") == (V{"keep", "back"}) && c("open htop ") == V{} && c("log f") == (V{"find", "follow"}) && c("log show") == V{} && c("read c") == (V{"counter", "calendar"}));
  ZEN_CHECK(c("send @living.d") == V{"@living.desk"} && c("ask @living.mail living.m") == V{"living.mail.Post"});
  ZEN_CHECK(c("ask @living.mail living.mail.Post to=ada t") == (V{"tag=", "text="}));
  ZEN_CHECK(c("load counter bu") == V{"bulib.dll"} && c("load counter x --w") == V{"--watch"} && c("> sta").empty() && c("Hello sta").empty());
}

ZEN_TEST("a folder that Windows put on the PATH since is found, after those there were") {
  ZEN_CHECK_SAME(with_folders_of("C:\\Windows;C:\\Git\\cmd", {"C:\\Users\\ada\\Python314\\;c:\\git\\CMD\\;", "C:\\WINDOWS;C:\\new"}), "C:\\Windows;C:\\Git\\cmd;C:\\Users\\ada\\Python314;C:\\new");
  ZEN_CHECK_SAME(with_folders_of("C:\\Windows;", {"", "C:\\new"}), "C:\\Windows;C:\\new");
  ZEN_CHECK_SAME(with_folders_of("C:\\Windows", {"C:\\Windows\\"}), "C:\\Windows");
  // Windows' own `python` is a name that only offers the Store: a real one that came since goes before it.
  ZEN_CHECK_SAME(with_folders_of("C:\\Windows;C:\\Users\\ada\\AppData\\Local\\Microsoft\\WindowsApps;C:\\x", {"C:\\Python314"}), "C:\\Windows;C:\\Python314;C:\\Users\\ada\\AppData\\Local\\Microsoft\\WindowsApps;C:\\x");
}

ZEN_TEST("no words steer, hide or turn around what stands beside them") {
  ZEN_CHECK_SAME(harmless("C:\\new\\table caf\xc3\xa9 \xf0\x9f\x98\x80"), "C:\\new\\table caf\xc3\xa9 \xf0\x9f\x98\x80");
  ZEN_CHECK_SAME(harmless("\x1b[2J\x07\x7f"), "\xe2\x90\x9b[2J\xe2\x90\x87\xe2\x90\xa1");
  ZEN_CHECK_SAME(harmless("a\xe2\x80\xae" "b\xe2\x81\xa6" "c\xe2\x80\x8b" "d\xc2\x9b"), "a<202E>b<2066>c<200B>d<9B>");
  ZEN_CHECK_SAME(harmless("one\ntwo"), "one\xe2\x8f\x8e two");
  ZEN_CHECK_SAME(harmless("one\ntwo\r", true), "one\ntwo\xe2\x90\x8d");
}
