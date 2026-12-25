// The word `alias`: what comes of it is known before anything is written, whatever is wrong with it is said and writes nothing,
// and nobody's file is another afterwards but for the one row.

#include "alias_word.hpp"
#include "line_words.hpp"

#include <zengine/rehearsal.hpp>

#include <chrono>
#include <fstream>

using namespace terminal;
using Kind = Resolved::Kind;

namespace {

struct Set {
  Aliases aliases;
  Around around;
  explicit Set(const std::string& own = {}, const std::string& tools = {}) {
    aliases.add(own, "aliases.txt", false);
    aliases.add(tools, "hermes.txt", true);
    around.aliases = &aliases;
    around.standing = {false, "joshua", "no session is up here", 7}; // so nothing here leans on one
    around.key = [](const std::string& key) {
      const std::string k = small(key);
      return k == "ctrl+l" || k == "ctrl + l" ? Around::KeyIs{"Ctrl+L", "", ""} : k == "ctrl+0" ? Around::KeyIs{"Ctrl+0", "", "at the line that key is `Usual size` until then"} : Around::KeyIs{"", "'" + key + "' cannot be one", ""};
    };
  }
  Resolved operator()(const std::string& line) const { return resolve(line, around); }
  std::string row(const std::string& line) const {
    const Row r = row_of((*this)(line));
    return r.does + (r.faint.empty() ? "" : " | " + r.faint);
  }
  /// What is wrong with it and what would do; "goes" when nothing is. A line that Tab puts in has a > before it.
  std::string why(const std::string& line) const {
    const Resolved r = (*this)(line);
    return r.acts() ? "goes" : r.wrong + (r.right.empty() ? "" : (r.kind == Kind::Near ? " > " : " | ") + r.right);
  }
  AliasPlan plan(const std::string& words) const { return alias_of(words, around); }
};

} // namespace

ZEN_TEST("an alias is put in, shown, listed and taken out, and each says before Enter what it will do") {
  const Set s("tidy = drop garden\ntrace {n} = notes --since {n}\nkey Ctrl+L = who\n", "lights = do lamp press:Space\n");
  ZEN_CHECK_SAME(s.row("alias light = lift ada"), std::string("puts in your alias: light = lift ada | just now it could do nothing: no session is up here"));
  ZEN_CHECK_SAME(s.row("alias up = start"), std::string("puts in your alias: up = start | it comes to: start"));
  ZEN_CHECK_SAME(s.row("alias tidy = start"), std::string("puts in your alias: tidy = start   in the place of: drop garden | it comes to: start"));
  ZEN_CHECK_SAME(s.row("alias TIDY  =  drop garden").substr(0, 15), std::string("changes nothing"));
  ZEN_CHECK_SAME(s.row("alias drop tidy"), std::string("takes out your alias: tidy = drop garden | its line is said, so that you can put it back"));
  ZEN_CHECK_SAME(s.row("alias up {name} = add {name}"), std::string("puts in your alias: up {name} = add {name} | it comes to: add {name}"));
  ZEN_CHECK(s("alias").acts() && s("alias tidy").acts() && s("alias trace").acts() && s("alias drop trace {n}").acts() && s("alias key ctrl+l").acts() && s("alias Ctrl+L").acts());
  const std::string all = said_of_aliases(s.plan(""), s.around);
  ZEN_CHECK_SAME(all, std::string("tidy        drop garden\ntrace {n}   notes --since {n}\nkey Ctrl+L  who\nfrom hermes.txt:\nlights      do lamp press:Space\n`alias <name>` says more about one, and `alias drop <name>` takes one of yours out."));
  ZEN_CHECK_SAME(said_of_aliases(s.plan("trace"), s.around), std::string("trace {n} = notes --since {n}\n  just now it could do nothing: no session is up here\n  `alias drop trace {n}` takes it out."));
  ZEN_CHECK_SAME(said_of_aliases(s.plan("lights"), s.around).substr(0, 28), std::string("lights = do lamp press:Space"));
  ZEN_CHECK(said_of_aliases(Set().plan(""), Set().around).starts_with("You have none yet."));
}

ZEN_TEST("what would not do is said in words, before anything is written") {
  const Set s("tidy = drop garden\nkt {rest...} = post kt {rest...}\nround = and round\n", "lights = do lamp press:Space\n");
  const std::string own = "is a word of WeaverOS's own, and stays that > alias my-";
  for (const auto& [line, why] : std::initializer_list<std::pair<const char*, std::string>>{
           {"alias status = who", "'status' " + own + "status = who"},
           {"alias exit = who", "'exit' " + own + "exit = who"},
           {"alias alias = who", "'alias' " + own + "alias = who"},
           {"alias drop tidy = who", "'drop' " + own + "drop tidy = who"}, // so nothing is taken out by a slip
           {"alias again = again", "these aliases go round and end in nothing: again, then again"},
           {"alias and round = round", "these aliases go round and end in nothing: and round, then round, then and round"},
           {"alias Ctrl+L = who", "a key has the word `key` before it > alias key Ctrl+L = who"},
           {"alias f5 = who", "a key has the word `key` before it > alias key f5 = who"},
           {"alias key Alt+L = who", "'Alt+L' cannot be one | alias key Ctrl+L = who"},
           {"alias key Ctrl+L = tell {who}", "a key brings no words with it, so {who} would stay as it is"},
           {"alias greet = post $1 hello $2", "a place is written {a} here, in the name and in the line > alias greet {a} {b} = post {a} hello {b}"},
           {"alias all = post vision $@", "a place is written {a} here, in the name and in the line > alias all {rest...} = post vision {rest...}"},
           {"alias see = read $r3.name", "$r3 is an answer of now, and will be another the next time | a place for it, such as {n}, which is asked for each time"},
           {"alias t = notes --since {n}", "{n} stands in the line and not in the name, so nobody could say what it is > alias t {n} = notes --since {n}"},
           {"alias t {n} = status", "{n} stands in the name and not in the line, so what one types there would be lost | alias t {n} = status {n}"},
           {"alias t {n} {n} = notes {n}", "two of its places are called {n} | alias <name> = <line>"},
           {"alias t {rest...} {n} = post {n} {rest...}", "{rest...} takes all that is left, so it comes last | alias <name> = <line>"},
           {"alias t{n} = notes {n}", "a place stands by itself, with a space on both sides: {who} | alias <name> = <line>"},
           {"alias {all...} = post vision {all...}", "that would take every line you type: it wants a word of its own first | alias tell {all...} = post vision {all...}"},
           {"alias kt lamp = status", "'kt {rest...}' stands before it in aliases.txt and takes it, so this one would never be heard | another name, or its row above that one, by your editor"},
           {"alias lights = status", "'lights' is an alias of hermes.txt's already, and with two of them neither would do anything | another name"},
           {"alias ho = staus", "'staus' is no command, and nearly one > alias ho = status"},
           {"alias gs = git status", "'git status' is a line for a shell > alias gs = shell git status"},
           {"alias hi = good morning", "'good morning' is no command. A sentence, to whom you talk to here, begins with > > alias hi = > good morning"},
           {"alias l = load garden", "'load' wants a path | load <name> <path> [--assets <assets>] [--watch]"},
           {"alias q = post ada \"hello", "a quote is opened and not closed | post ada \"hello\""},
           {"alias q = \"drop garden\"", "the line stands there without quotes around it > alias q = drop garden"},
           {"alias \"q\" = who", "a name has no quotes in it; it may be several words | alias <name> = <line>"},
           {"alias # note = who", "a row that begins with # is a remark in that file, and does nothing | alias note = who"},
           {"alias > hi = who", "what begins with > is a letter, so that name would never be heard | alias <name> = <line>"},
           {"alias tidy =", "there is nothing after the =, and nothing is taken out by that > alias drop tidy"},
           {"alias new =", "there is nothing after the = yet | alias new = <line>"},
           {"alias = who", "it has no name yet: that stands before the = | alias <name> = <line>"},
           {"alias ll='drop garden'", "there is a space on both sides of the = > alias ll = drop garden"},
           {"alias up start", "a = stands between the name and the line > alias up = start"},
           {"alias nothing", "there is no alias 'nothing' | alias nothing = <line>"},
           {"alias list", "`alias` alone lists them, and `alias <name>` shows one > alias"},
           {"alias remove tidy", "an alias is taken out by `alias drop` > alias drop tidy"},
           {"unalias tidy", "an alias is taken out by `alias drop` > alias drop tidy"},
           {"alias drop", "'alias drop' wants the name of one | alias drop <name>"},
           {"alias drop nothing", "there is no alias 'nothing' | `alias` lists them"},
           {"alias drop lights", "'lights' is an alias of hermes.txt's, and goes with that file"},
           {"alias a\nb = who", "a command is one line, and this is more | > alias a\nb = who"},
           {"alias a = who\x1b[2J", "there is something in it that cannot be seen: who\xe2\x90\x9b[2J"}})
    ZEN_CHECK_SAME(std::string(line) + ": " + s.why(line), std::string(line) + ": " + why);
  if (root_is_there) ZEN_CHECK_SAME(s.why("alias admin = root"), std::string("root is opened by its own word, and never by an alias | root"));
}

ZEN_TEST("a sentence may have any sign in it, and a line that is wrong only today goes in") {
  Set s;
  for (const char* line : {"alias hi = > say \"hello\" to all", "alias big = > it is 5\" wide", "alias cost = > that is $1 and $r3", "alias tell {rest...} = > {rest...}", "alias top = run htop", "alias mine = launch garden", "alias n {n} = notes --since {n}",
                           "alias key Ctrl+L = who", "alias two = up two", "alias say {words...} = post ada \"{words...}\""}) {
    if (std::string(line).ends_with("up two")) s.aliases.add("up {what} = launch {what}\n", "aliases.txt", false); // an alias may lead to another
    ZEN_CHECK_SAME(std::string(line) + ": " + s.why(line), std::string(line) + ": goes");
  }
  ZEN_CHECK_SAME(s.plan("big = > it is 5\" wide").wish.line, std::string("> it is 5\" wide"));
  ZEN_CHECK_SAME(s.row("alias key ctrl+0 = who"), std::string("puts in your alias: key Ctrl+0 = who   (at the line that key is `Usual size` until then) | just now it could do nothing: no session is up here"));
}

ZEN_TEST("nothing in the file is another but the one row") {
  const Set none;
  const auto put = [&](const std::string& file, const std::string& words) {
    const Set s(file);
    return with_it_done(file, s.plan(words));
  };
  const std::string file = "\xef\xbb\xbf# mine, \xc3\xa4 and so on\r\n\r\n  go   =  status  \r\n#old = who\r\n\ttidy = drop garden\r\nwhat is this\r\n   \r\nlast = who";
  ZEN_CHECK_SAME(put(file, "up = start"), file + "\r\nup = start\r\n");
  ZEN_CHECK_SAME(put(file, "tidy = start"), std::string("\xef\xbb\xbf# mine, \xc3\xa4 and so on\r\n\r\n  go   =  status  \r\n#old = who\r\n\ttidy = start\r\nwhat is this\r\n   \r\nlast = who"));
  ZEN_CHECK_SAME(put(file, "drop tidy"), std::string("\xef\xbb\xbf# mine, \xc3\xa4 and so on\r\n\r\n  go   =  status  \r\n#old = who\r\nwhat is this\r\n   \r\nlast = who"));
  ZEN_CHECK_SAME(put(file, "drop last"), std::string("\xef\xbb\xbf# mine, \xc3\xa4 and so on\r\n\r\n  go   =  status  \r\n#old = who\r\n\ttidy = drop garden\r\nwhat is this\r\n   \r\n"));
  ZEN_CHECK_SAME(put(file, "drop go"), std::string("\xef\xbb\xbf# mine, \xc3\xa4 and so on\r\n\r\n#old = who\r\n\ttidy = drop garden\r\nwhat is this\r\n   \r\nlast = who"));
  ZEN_CHECK_SAME(put("\xef\xbb\xbfgo = status\n", "drop go"), std::string("\xef\xbb\xbf")); // the mark that an editor put there stays
  ZEN_CHECK_SAME(put("a = who\n", "b = start"), std::string("a = who\nb = start\n"));
  ZEN_CHECK_SAME(put("trace {n} = notes {n}\n", "trace {from} = notes --since {from}"), std::string("trace {from} = notes --since {from}\n")); // the name with it, or the place would stay empty
  // What was put in is read as it was meant, and taken out leaves what was there.
  for (const char* words : {"up = start", "ask {who} {words...} = post {who} {words...}", "key Ctrl+L = who", "hi = > a = b, \"so\""}) {
    const Set s(file);
    const AliasPlan p = s.plan(words);
    const std::string with = with_it_done(file, p);
    const Set then(with);
    ZEN_CHECK_SAME(then.plan(p.wish.name).has, p.wish.line);
    ZEN_CHECK_SAME(with_it_done(with, then.plan("drop " + p.wish.name)), file + "\r\n");
  }
}

ZEN_TEST("a file that changed meanwhile, or is none of ours to write, stays as it is") {
  const std::filesystem::path file = std::filesystem::temp_directory_path() / "weaveros-test-alias.txt";
  static std::string wrote;
  const auto write = [](const std::filesystem::path& f, const std::string& text) { std::ofstream(f, std::ios::binary) << text; return wrote = text, true; };
  const auto has = [&](const std::string& text) { std::ofstream(file, std::ios::binary) << text, wrote = "nothing"; };
  const Set s("tidy = drop garden\n");
  has("tidy = drop garden\n");
  const AliasDone done = carry_out(s.plan("tidy = start"), file, write);
  ZEN_CHECK_SAME(done.words, std::string("'tidy' stands for `start` now. `alias tidy = drop garden` has it as it was."));
  ZEN_CHECK_SAME(wrote, std::string("tidy = start\n"));
  has("tidy = who\n");
  for (const char* words : {"tidy = start", "drop tidy"}) {
    const AliasDone late = carry_out(s.plan(words), file, write);
    ZEN_CHECK(!late.ok && wrote == "nothing" && late.words.contains("was changed just now: 'tidy' is `who`"));
  }
  has(std::string("\xff\xfet\0i\0", 6));
  ZEN_CHECK(!carry_out(s.plan("up = start"), file, write).ok && wrote == "nothing");
  has("tidy = drop garden\n");
  ZEN_CHECK(carry_out(s.plan("tidy = drop garden"), file, write).ok && wrote == "nothing"); // it is so already
  ZEN_CHECK_SAME(carry_out(s.plan("drop tidy"), file, write).words, std::string("'tidy' is taken out. `alias tidy = drop garden` puts it back."));
  std::filesystem::remove(file);
  ZEN_CHECK(carry_out(Set().plan("up = start"), file, write).ok && wrote.starts_with("up = start"));
  std::filesystem::remove(file);
}

ZEN_TEST("a reward's alias goes in under a name of one's own, and what it does is known at each letter") {
  const Set s("t = who\n");
  const auto named = [&](const char* name) { return planned({AliasWish::What::Put, name, "start"}, s.around); };
  ZEN_CHECK(!named("").can() && !named("status").can() && named("st").can());
  ZEN_CHECK_SAME(named("t").has, std::string("who")); // one that they have: it is said what would go
  ZEN_CHECK_SAME(named("st").then, std::string("it comes to: start"));
}

ZEN_TEST("aliases that make aliases take no time, however many of them somebody pastes") {
  std::string line, file;
  for (int i = 0; i < 20; ++i) line += "alias up" + std::to_string(i) + " = ", file += "in" + std::to_string(i) + " = alias x = in" + std::to_string(i + 1) + "\n";
  const auto began = std::chrono::steady_clock::now();
  (void)Set()(line + "start"), (void)Set(file)("in0");
  ZEN_CHECK(std::chrono::steady_clock::now() - began < std::chrono::milliseconds(200));
  ZEN_CHECK(Set()("alias up = alias down = stop").acts());
}

ZEN_TEST("Tab knows them, and the line that one is to stand for") {
  const Set s("tidy = drop garden\nkey Ctrl+L = who\n");
  const There there{{"garden"}, {}, {}, {}, {}};
  const auto c = [&](const char* typed) { return completions(typed, s.aliases, there); };
  using V = std::vector<std::string>;
  ZEN_CHECK(c("ali") == V{"alias"} && c("alias ti") == V{"tidy"} && c("alias drop t") == V{"tidy"} && c("alias dr") == V{"drop"});
  ZEN_CHECK(c("alias up = sta") == (V{"start", "status"}) && c("alias up = drop g") == V{"garden"});
}
