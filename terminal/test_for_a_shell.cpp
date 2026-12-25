// Which lines are for a shell though nobody said so, and which are somebody's sentence all the same: both ways, a case in each row.

#include "for_a_shell.hpp"

#include <zengine/rehearsal.hpp>

#include <set>

using namespace terminal;

namespace {
/// What is on this PC beside what everybody knows. `find`, `more`, `sort` and `where` are on each Windows.
bool there(const std::string& name) {
  static const std::set<std::string> all{"terraform", "notepad", "claude", "find", "more", "sort", "where", "print", "mode", "replace", "route", "query", "review", "build", "git", "python", "powercfg", "as", "import", "display"};
  return all.contains(name);
}
std::string of(const std::string& line) { return line + (is_for_a_shell(line, there) ? "  ->  a shell" : "  ->  a letter"); }
} // namespace

ZEN_TEST("a line that begins as a shell's does is one for a shell") {
  for (const char* line : {"git status", "ls", "dir", "cd ..", "git", "ls -la", "cd my projects", "cd C:\\src", "git commit -m \"it does not work, please look\"", "git log --since yesterday", "git add .", "git push origin main",
                           "mkdir pictures", "cat x", "cat notes.md", "mv a b", "cp a.txt b.txt", "rm -rf build", "del old.txt", "echo hello", "whoami", "ipconfig /all", "python build.py", "python", "pip install flask",
                           "npm run dev", "cmake --build build", "docker compose up", "ssh ada@server", "curl https://example.org/x", "tar xf x.tar", "wsl --shutdown", "gh pr list --state all", "explorer .", "ps aux | grep python",
                           "Get-ChildItem", "Get-ChildItem -Recurse", "Remove-Item old.txt", "Select-String moon *.md", ".\\build.ps1", "./run.sh all", "C:\\tools\\x.exe --fast", "build.cmd", "$env:PATH",
                           "terraform plan", "notepad notes.txt", "notepad", "powercfg /batteryreport", // on this PC, and in no list
                           "find . -name notes.md", "find /i \"moon\" notes.txt", "sort -r notes.txt", "more notes.txt", "type notes.txt", "type C:\\notes.txt", "tail -f log.txt", "copy a.txt b.txt", "where python", "where git", "which cmake",
                           "tree /f", "tree", "date", "ping github.com", "ping 8.8.8.8", "kill 1234", "code .", "code main.cpp", "make -j8", "make clean", "go build ./...", "go mod tidy", "net use", "set A=1", "touch a.txt", "claude --version",
                           "java -jar x.jar", "test -f x.txt", "find . -type f -name all"})
    ZEN_CHECK_SAME(of(line), std::string(line) + "  ->  a shell");
}

ZEN_TEST("a sentence that merely begins so is a letter") {
  for (const char* line : {"find the letter from ada", "sort this out for me", "more of that, please", "find ada", "find notes.md for me", "find it", "sort these by date", "sort notes.txt by name", "more", "more light", "more notes.md, please",
                           "where is the desk?", "where were we", "where next", "which one", "which of the two is faster?", "type it again", "type the name in", "copy that", "copy the second row", "move it to the left", "make it blue",
                           "make the letters larger", "make clean code a habit", "make a quest about git", "time for bed", "time is up", "date of the release?", "tree behind the house", "top of the list", "kill it", "kill the lamp",
                           "go on", "go ahead", "go", "go test it on the phone", "go run the tests", "write README.md", "write a test for it", "write notes.txt, one row for each day", "edit main.cpp", "edit C:\\src\\main.cpp", "delete the old one",
                           "delete old.txt", "test it", "test", "test the new window", "print the report", "code looks good", "code review for #64, please", "replace the lamp", "format the table", "compare a.md with b.md", "copy a.txt to b.txt", "watch out", "wait", "wait for ada",
                           "set it to five", "say hello to ada", "look at https://example.org/x", "ping me when it is done", "ping ada", "ping ada@example.org", "yes", "yes please", "no", "for now it is fine", "if it rains, close the window", "while you are at it",
                           "review the change", "review this", "build it", "as usual", "import garden", "display more", // and there is a program called so
                           "git is broken again, can you look?", "git push failed with a red line", "git push please", "git status?", "python or node, which one?", "python is what I would use", "cat food is gone", "cat pictures please",
                           "cd to the downloads folder", "ls and dir do the same", "dir is empty", "diff looks good", "echo is on", "curl it and show me", "docker first, then the rest", "ssh does not work from here", "ssh doesn\xe2\x80\x99t work",
                           "explorer hangs", "ip of the new server?", "npm install worked", "node seems slow", "terraform is slow", "terraform or not?", "notepad please", "claude is slow today", "claude, are you there?", "claude fix the tests",
                           "Git status is red", "Find the letter", "Sort it", "ps: the lamp is fixed", "ls, dir: what is the difference", "Well-Known names", "read-only mode, please", "ls\ndir\n", "\"git status\" says nothing", "thanks", "why?",
                           "C:\\new\\table is where it is", "$5 is too much", "./build.sh fails, can you look?", "Get-ChildItem is slow, why?", "x"})
    ZEN_CHECK_SAME(of(line), std::string(line) + "  ->  a letter");
}

ZEN_TEST("where nobody knows what is on the PC, only what everybody knows is a shell's") {
  ZEN_CHECK(!is_for_a_shell("terraform plan", {}) && is_for_a_shell("git status", {}) && is_for_a_shell("find . -name x", {}) && !is_for_a_shell("where terraform", {}));
  ZEN_CHECK(!is_for_a_shell("", there) && !is_for_a_shell("   ", there));
}
