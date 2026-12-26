// What stands between two fences: its steps, and what makes it none; and what a shell says of itself.

#include "block.hpp"
#include "for_a_shell.hpp"
#include "keys.hpp"
#include "shell_says.hpp"
#include "things.hpp"

#include <zengine/rehearsal.hpp>

#include <initializer_list>

using namespace terminal;

namespace {
/// "1 cd x | 2 git pull" for a block that is one thing, "words" where its rows are what they are, "none".
std::string is(const std::string& s, bool for_shell = true) {
  std::vector<BlockRow> rows;
  for (std::size_t at = 0; at <= s.size();) {
    const std::size_t end = std::min(s.find('\n', at), s.size());
    rows.push_back({at, s.substr(at, end - at)}), at = end + 1;
  }
  const Block b = block_of(rows, for_shell, {[](const std::string& line) { return line == "restart" || line.starts_with("take ") || line.starts_with("launch "); },
                                             [](const std::string& line) { return line.starts_with("git ") || line.starts_with("cd ") || line.starts_with("$"); }, [](const std::string& words) { return words.contains("\\\\"); }});
  if (b.is != Block::Is::Whole) return b.is == Block::Is::Words ? "words" : "none";
  std::string out;
  for (std::size_t i = 0; i < b.steps.size(); ++i) {
    const Step& step = b.steps[i];
    out += (i ? " | " : "") + std::string(step.shell ? "$ " : "> ") + step.line;
    if (!step.line.contains('\n') && s.substr(step.at, step.size) != step.line) out += " BUT THERE STANDS " + s.substr(step.at, step.size);
  }
  return out;
}
bool more(const std::string& s, bool* odd = nullptr) { return asks_for_more(s, true, odd); }
} // namespace

ZEN_TEST("a block for a shell is one thing, with its steps in their order") {
  for (const auto& [words, what] : std::initializer_list<std::pair<const char*, const char*>>{
           {"cd C:\\a\ngit pull --ff-only\ngit rev-parse HEAD", "$ cd C:\\a | $ git pull --ff-only | $ git rev-parse HEAD"},
           {"gh auth status", "$ gh auth status"},
           {"\n# first this\ncd C:\\a\n\n  # and then\ngit pull\n", "$ cd C:\\a | $ git pull"},
           {"   cd C:\\a\n   git pull  ", "$ cd C:\\a | $ git pull"}, // under a row of a list
           {"start notepad\nrestart\ntake a.zip", "$ start notepad | $ restart | $ take a.zip"}, // its fence says whom it is for
           {"$w = \"C:\\a b\"\ngit -C $w fetch\n(Get-Content \"$w\\x.json\" -Raw).Replace(\"a\", \"b\") | Set-Content \"$w\\x.json\"", "$ $w = \"C:\\a b\" | $ git -C $w fetch | $ (Get-Content \"$w\\x.json\" -Raw).Replace(\"a\", \"b\") | Set-Content \"$w\\x.json\""},
           {"gh release create v0.1.0 --notes-file RELEASE-NOTES.md (Get-ChildItem weaveros*, install.sh, SHA256SUMS).Name", "$ gh release create v0.1.0 --notes-file RELEASE-NOTES.md (Get-ChildItem weaveros*, install.sh, SHA256SUMS).Name"},
           {"Set-Content $f -Value \"[ZoneTransfer]`r`nZoneId=3\"", "$ Set-Content $f -Value \"[ZoneTransfer]`r`nZoneId=3\""}})
    if (!as_on_linux) ZEN_CHECK_SAME(is(words), std::string(what));
}

ZEN_TEST("a step may have several rows, where the shell would ask for more") {
  if (as_on_linux) {
    ZEN_CHECK_SAME(is("cd a\nif true; then\n  git pull\nfi\ncd y"), std::string("$ cd a | $ if true; then\n  git pull\nfi | $ cd y"));
    ZEN_CHECK_SAME(is("git commit \\\n  -m x\ncd y"), std::string("$ git commit \\\n  -m x | $ cd y"));
    return;
  }
  ZEN_CHECK_SAME(is("if (Test-Path x) {\n  git pull\n}\ncd y"), std::string("$ if (Test-Path x) {\n  git pull\n} | $ cd y"));
  ZEN_CHECK_SAME(is("Get-ChildItem |\n  Sort-Object\ncd y"), std::string("$ Get-ChildItem |\n  Sort-Object | $ cd y"));
  ZEN_CHECK_SAME(is("git commit `\n  -m x"), std::string("$ git commit `\n  -m x"));
  ZEN_CHECK_SAME(is("$x = @'\n}{ \"\n'@\ncd y"), std::string("$ $x = @'\n}{ \"\n'@ | $ cd y"));
  ZEN_CHECK(more("(") && more("\"a") && more("'a''") && more("a |") && more("a `") && more("@{ a = 1") && more("$x =") && more("$x = @\"\nx\n\"") && more("f(1,"));
  ZEN_CHECK(!more("a \"(\"") && !more("'a''b'") && !more("a `(") && !more("\"a`\"b\"") && !more("echo a # (") && !more("a#(b)") && !more("$x = @\"\nx (\n\"@") && !more(""));
  bool odd = false;
  ZEN_CHECK((void(more("a )", &odd)), odd) && (void(more("a <# x #> b", &odd)), odd));
}

ZEN_TEST("bash asks for more where one of its words has no end yet") {
  const auto more = [](const char* s) { return asks_for_more(s, false); };
  ZEN_CHECK(more("if true; then") && more("if true; then\n  if x; then\n  y\nfi") && more("for x in a b; do") && more("while ! grep a b; do\nsleep 1") && more("a &&") && more("a \\") && more("f() {") && more("echo 'a") && more("git log `") && !more("echo `date`"));
  ZEN_CHECK(!more("if true; then\n  y\nfi") && !more("for x in a b; do echo $x; done") && !more("echo if") && !more("git commit -m 'for x'") && !more("iffy") && !more("a#(b)") && !more("ls for") && !more("[ -f x ]"));
  bool odd = false;
  for (const char* s : {"fi", "cat <<EOF\nshutdown\nEOF", "echo )", "done; ls"}) ZEN_CHECK((asks_for_more(s, false, &odd), odd));
}

ZEN_TEST("what an eye would miss makes a block none, and none of its rows is anything") {
  for (const char* words : {"cd a\ngit pull\xe2\x80\xae x", "cd a\ngit\xe2\x80\x8b pull", "cd a\n\xd1\x81" "d b", "cd a                                                            ; shutdown /s", "cd a\n# a remark\xe2\x80\xae that turns",
                            "cd \\\\there\\share\ngit pull", "cd a\ngit commit -m \xe2\x80\x9cx\xe2\x80\x9d", "cd a\n\tgit pull\tx"})
    ZEN_CHECK_SAME(std::string(words) + " -> " + is(words), std::string(words) + " -> none");
  ZEN_CHECK_SAME(is("restart\nroot\nlaunch x", false), std::string("none"));
  if (as_on_linux) {
    for (const char* words : {"cd a\ngit commit -m \"x", "cd a )\ngit pull", "git commit\n  -m x\ncd y", "cat x\n| sh\ncd y", "cat <<E\ncd a\nE", "if true; then\ncd a"}) ZEN_CHECK_SAME(std::string(words) + " -> " + is(words), std::string(words) + " -> none");
    return;
  }
  // Half of a line, and what would be read as the rest of the one before it.
  for (const char* words : {"cd a\ngit commit -m \"x", "if (1) {\ncd a", "cd a )\ngit pull", "git commit\n  -m x\ncd y", "Get-Item a\n| Remove-Item\ncd y", "git log \\\nstatus", "cd a <# x\n#> ; shutdown /s"}) ZEN_CHECK_SAME(std::string(words) + " -> " + is(words), std::string(words) + " -> none");
}

ZEN_TEST("without a name on its fence each step goes where it is meant for, and words stay words") {
  ZEN_CHECK_SAME(is("take a.zip\nlaunch a", false), std::string("> take a.zip | > launch a"));
  ZEN_CHECK_SAME(is("cd a\ngit pull\nrestart", false), std::string("$ cd a | $ git pull | > restart"));
  ZEN_CHECK_SAME(is("restart", false), std::string("> restart"));
  ZEN_CHECK_SAME(is("restart\nand then wait for a minute", false), std::string("words"));
  ZEN_CHECK_SAME(is("a table\nof words", false), std::string("words"));
  ZEN_CHECK_SAME(is("\n\n# nothing", false), std::string("words"));
  if (!as_on_linux) ZEN_CHECK(is("take C:\\a\\\nlaunch x", false) == "words" && is("cd C:\\a\\\ngit pull") == "$ cd C:\\a\\ | $ git pull");
}

ZEN_TEST("a shell is believed by a word that only its own prompt has") {
  ShellSays s;
  s.hears("other;D;1;1;0", "mine"), s.hears("other;B;;", "mine"), s.hears("", "mine"), s.hears("mine", "mine"), s.hears(";B;;", "");
  ZEN_CHECK(!s.says && s.prompts == 0);
  s.hears("mine;D;1;0;3", "mine");
  ZEN_CHECK(s.says && s.ran && !s.good && s.code == 3 && !s.at_prompt);
  s.hears("mine;B;UFMgQzpcPiA=;QzpcYSBi", "mine");
  ZEN_CHECK(s.at_prompt && s.prompts == 1 && s.prompt == "PS C:\\> " && s.in == "C:\\a b");
  s.hears("mine;B;UFMgQzpcPiA=;QzpcYSBi", "mine");
  ZEN_CHECK(s.at_prompt && s.prompts == 1); // it was only drawn again: nothing was run in between
  s.hears("mine;D;0;1;", "mine"), s.hears("mine;B", "mine");
  ZEN_CHECK(!s.ran && s.good && s.code == 0 && s.prompts == 2 && s.prompt.empty());
  // One that says no words of its prompt: they are what stands before the mark.
  s.hears("mine;D;1;1;0", "mine"), s.hears("mine;B", "mine", "ada@pc:~$ "), s.hears("mine;M", "mine", "> "), s.hears("other;M", "mine", "# ");
  ZEN_CHECK(s.at_prompt && s.prompts == 3 && s.prompt == "ada@pc:~$ " && s.more == "> ");
  // And how the line before went is said by itself.
  for (const auto& [says, good, code] : std::initializer_list<std::tuple<const char*, bool, int>>{{"mine;S;0", true, 0}, {"mine;S;7", false, 7}, {"other;S;0", false, 7}, {"mine;S;$?", false, 0}, {"mine;S;", false, 0}, {"mine;S", false, 0}})
    s.hears(says, "mine"), ZEN_CHECK_SAME(std::string(says) + (s.good ? " good " : " wrong ") + std::to_string(s.code), std::string(says) + (good ? " good " : " wrong ") + std::to_string(code));
  ZEN_CHECK(new_word().size() == 24 && new_word() != new_word());
}
