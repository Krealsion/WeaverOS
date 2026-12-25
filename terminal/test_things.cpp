// What is a thing in somebody's words and what is none: a table, with letters as they were really written, and with some that were
// written to deceive. A sentence, a word in backticks that is no command, and half of a line are none.

#include "keys.hpp"
#include "line_words.hpp"
#include "looks.hpp"
#include "things.hpp"

#include <zengine/rehearsal.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
#include <thread>

using namespace terminal;

namespace {

struct Set {
  Aliases aliases;
  Around around;
  std::set<std::string> there;
  std::vector<std::string> looked; ///< what was asked for: nothing on another PC may ever be
  Eyes eyes;
  Set() {
    aliases.add("tidy = drop garden\nhello {who} = > good morning {who}\nadmin = root\n", "aliases.txt", false);
    around.aliases = &aliases;
    around.standing = {false, "joshua", "no session is up here", 0}; // what a line is does not hang on that
    if (as_on_linux) there = {"/home/vision/outbox/release", "/home/vision/outbox/release/MOVE-OVER.md", "/home/a b/c.txt"};
    else there = {"C:\\Users\\vision\\outbox\\release", "C:\\Users\\vision\\outbox\\release\\MOVE-OVER.md", "C:/programming/cpp", "C:\\a b\\c.txt", "C:\\x\\"};
    eyes.command = [this](const std::string& line) { return sound(line, around); };
    eyes.there = [this](const std::string& path) { return looked.push_back(path), std::optional<bool>(there.contains(path)); };
    eyes.elsewhere = [](const std::string& words) { return words.contains("\\\\") || words.contains("Z:"); };
  }
  /// "[command] take x.zip" for each, with " (2)" behind it for the block that it is in.
  std::string in(const std::string& words, bool whole = false) {
    std::string out;
    for (const Thing& t : things_in(words, eyes, whole)) {
      static constexpr const char* names[] = {"command", "shell", "file"};
      out += (out.empty() ? "" : " | ") + std::string(names[int(t.kind)]) + ": " + t.line + (t.block ? "+" : "");
      if (words.substr(t.at, t.size) != t.line) out += " BUT THERE STANDS " + words.substr(t.at, t.size);
    }
    return out;
  }
};

/// A path of this system's, as the table has them for Windows.
std::string here(std::string words) {
  if (!as_on_linux) return words;
  for (const auto& [from, to] : {std::pair{"C:\\Users\\vision\\outbox\\release\\MOVE-OVER.md", "/home/vision/outbox/release/MOVE-OVER.md"}, {"C:\\Users\\vision\\outbox\\release", "/home/vision/outbox/release"}, {"C:\\a b\\c.txt", "/home/a b/c.txt"}})
    for (std::size_t at = 0; (at = words.find(from, at)) != std::string::npos;) words.replace(at, std::string(from).size(), to), at += std::string(to).size();
  return words;
}

} // namespace

ZEN_TEST("a command in backticks or in a block is a thing, and so is what a shell would take") {
  Set s;
  for (const auto& [words, is] : std::initializer_list<std::pair<std::string, std::string>>{
           {"Type `take field.zip` when you like.", "command: take field.zip"},
           {"First `restart`, then `launch field`.", "command: restart | command: launch field"},
           {"`pass Vision`", "command: pass Vision"},
           {"Look at `live garden`; `live garden watered 7` and `live garden back` are the way there and back.", "command: live garden | command: live garden watered 7 | command: live garden back"},
           {"It goes by `tidy` too.", "command: tidy"}, // one's own word is a command
           {"The way back: `git status`, or `Get-ChildItem -Force`.", "shell: git status | shell: Get-ChildItem -Force"},
           {"`run git status`", "command: run git status"}, // and that is ours
           {"`powershell -ExecutionPolicy Bypass -File move-over.ps1`", "shell: powershell -ExecutionPolicy Bypass -File move-over.ps1"},
           {"`post ada \"it is there; have a look\"`", "command: post ada \"it is there; have a look\""},
           {"``` \nstatus\n```", "command: status"},
           {"```text\ntake a.zip\ntake b.zip\n```\nLater: `launch field`, `launch realm`.", "command: take a.zip+ | command: take b.zip+ | command: launch field | command: launch realm"},
           {"```\n> status\n$ who\n# a remark\n\napps\n```", "command: status+ | command: who+ | command: apps+"},
           {as_on_linux ? "```bash\nmake -j\n./x.sh\n```" : "```powershell\nPS C:\\a> cd C:\\src\n$x = 3\nstart.cmd\n```", as_on_linux ? "shell: make -j+ | shell: ./x.sh+" : "shell: cd C:\\src+ | shell: $x = 3+ | shell: start.cmd+"},
           {"| 2 | your terminal | `update the new terminal` | five minutes |", "command: update the new terminal"}})
    ZEN_CHECK_SAME(words + " -> " + s.in(words), words + " -> " + is);
  ZEN_CHECK_SAME(s.in("take field.zip", true), std::string("command: take field.zip")); // what one typed oneself, to have it again
  ZEN_CHECK_SAME(s.in("have a look at the garden", true), std::string());
}

ZEN_TEST("what is no command is none, however it is written") {
  Set s;
  for (const std::string& words : std::initializer_list<std::string>{
           "take field.zip", "Please take the garden, and close the door.", // with nothing around them they are a sentence
           "It is in `field.zip`, and `garden` knows it.", "`Allow this build`", "`y`", "` `", "``", "`", "an open ` one", "`waits for`", "`MOVE-OVER.md`", "`or`",
           "`launch <name>`", "`git commit -m \"...\"`", "`take ...`", "`load <name> <path>`", "`drop`", "`take`", "`log the garden`", // a blank, or half of it
           "`root`", "`admin`",                                      // that is opened by one's own hand
           "`staus`", "`> good morning`", "`hello ada`", "`Hello there`", // nearly one, and what is a letter
           "`git`", "`python`", "`Well-Known`", "`move-over.ps1`", "`C:\\gone\\weaveros.exe`",
           "```json\n{\"take\": \"field.zip\"}\nstatus\n```", "```cpp\nquit\n```"})
    ZEN_CHECK_SAME(words + " -> " + s.in(words), words + " -> ");
}

ZEN_TEST("what an eye would miss makes a line no thing") {
  Set s;
  const std::string far(60, ' ');
  for (const std::string& words : std::initializer_list<std::string>{
           "`take \xe2\x80\x8b" "field.zip`", "`take \xe2\x80\xae" "piz.dleif`", "`take\xc2\xa0" "field.zip`", "`status\xe2\x80\xa8" "shutdown now`", "`take <202E>field.zip`", "`take \xe2\x90\x9b[2Jfield.zip`", // it does not show, or shows as a picture of itself
           "`t\xd0\xb0" "ke field.zip`", "`take fi\xd0\xb5" "ld.zip`", "`take \xef\xbd\x86ield.zip`", "`git st\xd0\xb0tus`",                          // letters that look like ours
           "`take \xd7\x90\xd7\x91.zip`", "`post ada \xd8\xb3\xd9\x84`",                                                                              // and those that go the other way
           "`git log \xe2\x80\x93p`", "`echo \xe2\x80\x9chi\xe2\x80\x9d`", "`Get-Item \xe2\x80\x98x\xe2\x80\x99`",                                                                                              // PowerShell takes these for ours
           ("`git status;" + far + "Remove-Item x`"), ("`post ada hi" + far + "all`"), std::string("`git status\t; Remove-Item x`"),                     // the rest stands where nobody looks
           ("`run git log " + std::string(600, 'x') + "`"),
           "```\nstatus \xe2\x80\xae\n```",
           "`run \\\\there\\share\\x.exe`", "`take \\\\there\\x.zip`", "`git clone Z:\\x`"}) // a look alone would tell that PC
    ZEN_CHECK_SAME(words + " -> " + s.in(words), words + " -> ");
  ZEN_CHECK(as_it_looks("take f\xc3\xbcr-ada.zip") && as_it_looks("post ada caf\xc3\xa9 \xe6\x97\xa5\xe6\x9c\xac"));
}

ZEN_TEST("half of a line is none, nor is the other half, and what stands behind it does not follow on what was before") {
  Set s;
  for (const auto& [words, is] : std::initializer_list<std::pair<std::string, std::string>>{
           {"```\ndrop garden\n  --keep\n```", ""},
           {"```\ndrop garden\n--keep\nstatus\n```", "command: status"},
           {"```\ntake C:\\outbox\\\nfield.zip\n```", ""},
           {"```\ngit commit -m \"one\ntwo\"\ngit push\n```", "shell: git push"},
           {"```\ngit log `\nstatus\nwho\n```", "command: who"},
           {"```\nstatus\nnot a thing\nwho\napps\n```", "command: status | command: who+ | command: apps+"},
           {"```\ntake a.zip\ntake \xe2\x80\x8b" "b.zip\ntake c.zip\n```", "command: take a.zip | command: take c.zip"},
           {"`take\nfield.zip`", ""}})
    ZEN_CHECK_SAME(words + " -> " + s.in(words), words + " -> " + is);
  const std::string block = "```\nstatus\nwho\ngit status\napps\n```\n```\nmail\nlog\n```";
  const auto all = things_in(block, s.eyes);
  ZEN_CHECK(after(all, all[0]) == (std::vector<std::string>{"who", "apps"}) && after(all, all[1]) == std::vector<std::string>{"apps"} && after(all, all[2]).empty() && after(all, all[4]) == std::vector<std::string>{"log"});
}

ZEN_TEST("a file or a folder is a thing where it is there, and nothing is looked for on another PC") {
  Set s;
  for (const auto& [words, is] : std::initializer_list<std::pair<std::string, std::string>>{
           {"It is all in C:\\Users\\vision\\outbox\\release\\MOVE-OVER.md.", "file: C:\\Users\\vision\\outbox\\release\\MOVE-OVER.md"},
           {"(C:\\Users\\vision\\outbox\\release)", "file: C:\\Users\\vision\\outbox\\release"},
           {"`C:\\a b\\c.txt` and \"C:\\a b\\c.txt\", but not C:\\a b\\c.txt", "file: C:\\a b\\c.txt | file: C:\\a b\\c.txt"},
           {"C:\\Users\\vision\\outbox\\release\\MOVE-OVER.md:12 says so: C:\\Users\\vision\\outbox\\release: and", "file: C:\\Users\\vision\\outbox\\release\\MOVE-OVER.md | file: C:\\Users\\vision\\outbox\\release"},
           {"C:\\Users\\vision\\outbox\\release\\*.zip", ""},
           {"C:\\Users\\vision\\outbox\\gone.md and `C:\\gone`", ""},
           {"see https://x.org/C:/Users and file:///C:/Users and xC:\\Users", ""}})
    ZEN_CHECK_SAME(here(words) + " -> " + s.in(here(words)), here(words) + " -> " + here(is));
  if (!as_on_linux) {
    ZEN_CHECK_SAME(s.in("C:/programming/cpp, `C:\\x\\`"), std::string("file: C:/programming/cpp | file: C:\\x\\"));
    s.there.insert({"C:\\Users\\vision\\outbox\\release\\MOVE-OVER.md:hidden", "C:\\x\xe2\x80\x8b", "\\\\there\\x", "Z:\\x"});
    s.looked.clear();
    ZEN_CHECK_SAME(s.in("C:\\Users\\vision\\outbox\\release\\MOVE-OVER.md:hidden C:\\x\xe2\x80\x8b \\\\there\\x Z:\\x `Z:\\x` `\\\\there\\x`"), std::string());
    ZEN_CHECK(s.looked.empty());
  }
}

ZEN_TEST("the letter of the evening of the 24th has the things that a person would point at") {
  Set s;
  const std::string words = "| 1 | PowerShell | `powershell -ExecutionPolicy Bypass -File C:\\Users\\vision\\outbox\\release\\move-over.ps1` | what it will do, then one question: `y`. It ends with \"Ready: c2e496d\" |\n"
                            "| 2 | your **old** terminal | `update the new terminal` | asks about the **core**: `Allow this build` |\n"
                            "| 4 | PowerShell | the line of step 1 with ` -Finish` at its end | `y` once more. Then type `quit now` in the trial's window |\n"
                            "**Your games**, one after the other:\n```text\ntake C:\\Users\\vision\\outbox\\release\\games\\field\\field.zip\ntake C:\\Users\\vision\\outbox\\release\\games\\realm\\realm.zip\n```\n"
                            "- The keeper is gone: type `start`.\n- **`restart` goes to Vision as a letter, or `update: done`:** open `C:\\programming\\gone\\weaveros.exe`, and type `restart` there.\n";
  ZEN_CHECK_SAME(s.in(words), std::string("shell: powershell -ExecutionPolicy Bypass -File C:\\Users\\vision\\outbox\\release\\move-over.ps1 | command: update the new terminal | command: quit now | "
                                          "command: take C:\\Users\\vision\\outbox\\release\\games\\field\\field.zip+ | command: take C:\\Users\\vision\\outbox\\release\\games\\realm\\realm.zip+ | command: start | command: restart | command: restart"));
}

ZEN_TEST("what is on the disk is told a moment later, and a device, a stream and what is no text are none") {
  namespace fs = std::filesystem;
  const fs::path top = fs::temp_directory_path() / "weaveros-test-looks";
  fs::remove_all(top), fs::create_directories(top / "in");
  const auto write = [&](const char* name, const std::string& words) { std::ofstream(top / name, std::ios::binary) << words; return (top / name).string(); };
  const std::string page = write("page.md", "\xef\xbb\xbfone\r\ntwo\n"), odd = write("odd.txt", std::string("a\0b", 3)), broken = write("broken.txt", "caf\xe9"), large = write("large.txt", std::string(Looks::most + 1, 'x'));
  std::atomic<int> woke = 0;
  Looks looks([&] { ++woke; });
  const auto known = [&](const std::string& path) {
    for (int i = 0; i < 400 && !looks.at(path).known; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    return looks.at(path);
  };
  ZEN_CHECK(!looks.at(page).known); // the window does not wait for it
  ZEN_CHECK(known(page).there && known(page).size == 12 && !known(page).folder && known(top.string()).folder && known(top.string()).size == 5);
  ZEN_CHECK(!known((top / "gone.md").string()).there && woke > 0);
  if (!as_on_linux) { // where the name of a device can be an ordinary file's, it is left alone all the same
    const fs::path port = "\\\\?\\" + (top / "in" / "com1.txt").string();
    std::ofstream(port, std::ios::binary) << "x";
    const bool made = fs::is_regular_file(port), seen = known((top / "in" / "com1.txt").string()).there;
    fs::remove(port);
    ZEN_CHECK(made && !seen);
  }
  if (!as_on_linux) ZEN_CHECK(!known((top / "nul").string()).there && !known((top / "com1.txt").string()).there && !known((top / "aux").string()).there);
  for (const std::string& path : {page, odd, broken, large, (top / "gone.md").string()}) looks.read(path);
  std::vector<Looks::Page> pages;
  for (int i = 0; i < 400 && pages.size() < 5; ++i) {
    for (Looks::Page& each : looks.take()) pages.push_back(std::move(each));
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  ZEN_CHECK_SAME(pages.at(0).words + "|" + pages.at(1).wrong + "|" + pages.at(2).wrong + "|" + pages.at(3).wrong + "|" + pages.at(4).wrong, std::string("one\ntwo\n|it is no text|it is no text|it is too long to be read here|it is not there any more"));
  ZEN_CHECK(stays_here(top) && (as_on_linux || (!stays_here("\\\\there\\x") && !stays_here("//there/x"))));
  fs::remove_all(top);
}

ZEN_TEST("a letter of any length costs next to nothing to look through") {
  Set s;
  std::string many, long_one(900'000, '`');
  for (int i = 0; i < 4000; ++i) many += "`take field-" + std::to_string(i) + ".zip` and C:\\gone\\" + std::to_string(i) + "\n";
  const auto began = std::chrono::steady_clock::now();
  (void)s.in(many), (void)s.in(long_one), (void)s.in(std::string(200'000, '`')), (void)s.in(std::string(200'000, ' ') + "`"), (void)s.in("```\n" + std::string(100'000, '\n'));
  ZEN_CHECK(std::chrono::steady_clock::now() - began < std::chrono::milliseconds(400));
}
