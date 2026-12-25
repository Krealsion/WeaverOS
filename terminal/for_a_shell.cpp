#include "for_a_shell.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <set>
#include <string_view>

namespace terminal {

namespace {
using Names = std::set<std::string, std::less<>>;
bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool digit(char c) { return c >= '0' && c <= '9'; }

/// Of the shells, and tools that everybody knows. A line that begins so is a shell's, unless it reads as a sentence all the same: "git is
/// broken again, can you look?"
const Names shells_own{
    "cd", "chdir", "ls", "dir", "pwd", "pushd", "popd", "mkdir", "md", "rmdir", "rd", "cp", "mv", "rm", "ren", "del", "cat", "echo", "printf", "chmod", "chown", "ln", "grep", "egrep", "sed", "awk", "xargs", "wc", "uniq", "diff",
    "whoami", "hostname", "uname", "sudo", "su", "ps", "htop", "df", "du", "umount", "gzip", "gunzip", "unzip", "rsync", "systemctl", "journalctl", "apt", "apt-get", "dnf", "yum", "pacman", "findstr", "tasklist", "taskkill",
    "schtasks", "ipconfig", "ifconfig", "ip", "netstat", "nslookup", "tracert", "traceroute", "netsh", "robocopy", "xcopy", "icacls", "takeown", "systeminfo", "attrib", "chkdsk", "diskpart", "sfc", "dism", "reg", "regedit",
    "git", "gh", "python", "python3", "py", "pip", "pip3", "pipx", "uv", "node", "npm", "npx", "pnpm", "deno", "cmake", "ctest", "ninja", "gcc", "g++", "clang", "clang++", "cl", "msbuild", "dotnet", "cargo", "rustc", "rustup", "javac",
    "mvn", "gradle", "docker", "kubectl", "vim", "nvim", "gvim", "nano", "winget", "choco", "wsl", "cmd", "powershell", "pwsh", "bash", "sh", "zsh", "ssh", "scp", "sftp", "curl", "wget", "ffmpeg", "sqlite3", "psql", "jq", "rg", "tmux", "tar",
    "explorer"};
/// Words of every day that are a program or a shell's word too. One of these says nothing by itself: only what stands behind it does.
const Names of_every_day{
    "act", "assign", "at", "attach", "bat", "black", "brew", "bun", "calc", "call", "chalk", "change", "choice", "claude", "clip", "code", "color", "comp", "compact", "compare", "consent", "control", "convert", "copy", "cut", "date",
    "delete", "dig", "edit", "erase", "exit", "expand", "expect", "export", "false", "file", "find", "finger", "fish", "fold", "for", "foreach", "format", "free", "go", "group", "head", "helm", "hub", "if", "install", "java", "join", "just", "kill",
    "label", "last", "less", "link", "locate", "locator", "look", "magnify", "make", "man", "measure", "mode", "more", "mount", "net", "nice", "paste", "patch", "path", "pause", "ping", "poetry", "print", "query", "raise", "recover", "rename",
    "replace", "replay", "reset", "route", "say", "sc", "scoop", "screen", "script", "select", "service", "set", "sleep", "snap", "sort", "source", "split", "start", "strings", "subst", "switch", "tail", "task", "tee", "test", "time", "timeout",
    "title", "top", "touch", "trap", "tree", "true", "type", "users", "ver", "verify", "view", "vol", "wait", "wall", "watch", "where", "which", "while", "write", "yarn", "yes", "zip",
    // and what one asks somebody for, should there be a program that is called so
    "add", "apply", "ask", "build", "check", "clean", "compose", "dash", "deploy", "draw", "explain", "factor", "fix", "give", "host", "hunt", "let", "lint", "login", "mail", "merge", "note", "paint", "plan", "play", "please", "record", "release",
    "render", "review", "save", "see", "strip", "prove", "import", "truncate", "browse", "identify",
    // and what else one has on Linux by an ordinary word
    "apropos", "as", "bitmap", "bridge", "column", "composite", "display", "editor", "groups", "id", "info", "init", "locale", "logger", "manifest", "red", "scalar", "stream", "units", "who", "serve", "show", "sign", "size", "speak", "spell", "store", "sum", "sync", "tabs", "tell", "try", "use", "word"};
/// No program and no word of ours, and one letter beside one: live, face, take, read, theme.
const Names beside_ours{
    "alive", "began", "begins", "begun", "bold", "boot", "chose", "clone", "closed", "closer", "cold", "cost", "dead", "deep", "disk", "driven", "driver", "fact", "fail", "fake", "fate", "five", "gift", "gold", "heap", "held", "hole", "lack", "lead", "left",
    "life", "like", "line", "list", "lived", "lives", "lose", "loss", "lost", "loud", "love", "main", "mend", "moot", "most", "moved", "need", "noted", "oven", "pace", "past", "pictures", "port", "posts", "pressed", "pull", "quiet", "quite", "race", "rail",
    "ready", "real", "reap", "road", "room", "roots", "sake", "seed", "sell", "sent", "shelf", "slop", "smart", "spend", "states", "step", "taken", "tape", "them", "themes", "there", "these", "told", "wake"};
/// Of those, what goes with a file and is said to nobody: "type notes.txt". "write notes.txt" is asked of somebody as well.
const Names of_a_file{"bat", "code", "export", "fold", "head", "less", "more", "ping", "set", "source", "tail", "touch", "type"};
/// Of those, what nobody says as a whole letter.
const Names alone{"calc", "date", "id", "tree", "ver", "vol", "net", "top", "path"};
/// And those whose next word is a program: "where python".
const Names of_a_program{"where", "which", "man", "start", "time"};
/// The first word after some of them, where it can only be meant so.
bool goes_with(const std::string& first, const std::string& next) {
  static const std::set<std::pair<std::string, std::string>> all{{"go", "build"}, {"go", "run"}, {"go", "test"}, {"go", "mod"}, {"go", "fmt"}, {"go", "vet"}, {"make", "all"}, {"make", "clean"}, {"make", "install"}, {"make", "test"}, {"make", "check"},
                                                                 {"yarn", "add"}, {"yarn", "install"}, {"yarn", "build"}, {"yarn", "run"}, {"net", "use"}, {"net", "user"}, {"net", "view"}, {"net", "share"}, {"brew", "install"}, {"scoop", "install"}, {"claude", "mcp"},
                                                                 {"claude", "update"}, {"claude", "doctor"}, {"service", "--status-all"}};
  return all.contains({first, next});
}

/// Words that hold a sentence together. An option or a file's name is hardly ever one of them.
const Names small_words{
    "a", "about", "after", "again", "all", "already", "also", "always", "an", "and", "any", "anybody", "anything", "as", "at", "because", "before", "both", "but", "by", "each", "ever", "every", "everything", "first", "for", "from", "he", "her", "here", "him",
    "his", "how", "i", "if", "in", "instead", "into", "it", "its", "just", "later", "less", "maybe", "me", "mine", "more", "most", "my", "never", "next", "no", "not", "nothing", "now", "of", "off", "on", "once", "one", "only", "or", "other", "our",
    "out", "over", "she", "since", "so", "some", "somebody", "something", "still", "than", "that", "the", "their", "them", "then", "there", "these", "they", "this", "those", "to", "today", "together", "tomorrow", "tonight", "too", "under", "until", "up",
    "us", "very", "we", "what", "when", "whenever", "which", "while", "who", "whose", "why", "with", "without", "yesterday", "yet", "you", "your"};
const Names said_of{
    "am", "are", "aren't", "asked", "asks", "be", "been", "breaks", "broke", "broken", "can", "can't", "cannot", "could", "couldn't", "crashed", "crashes", "did", "didn't", "do", "does", "doesn't", "don't", "fails", "failed", "feels", "finds", "found", "freezes", "gave", "gets", "gives", "got", "had", "hangs", "has",
    "hasn't", "have", "haven't", "is", "isn't", "keeps", "looked", "looks", "may", "might", "must", "needs", "opens", "please", "ran", "runs", "said", "says", "seems", "should", "shouldn't", "shows", "started", "starts", "stopped", "stops", "thanks", "takes", "told", "took", "uses", "wants", "was", "wasn't", "went", "were", "weren't", "will",
    "won't", "worked", "works", "would", "wouldn't"};

bool ends_as_a_file(const std::string& w) {
  const std::size_t dot = w.rfind('.');
  return dot != std::string::npos && dot > 0 && w.size() - dot - 1 >= 1 && w.size() - dot - 1 <= 5 && std::ranges::all_of(w.substr(dot + 1), [](char c) { return letter(c) || digit(c); }) && std::ranges::any_of(w.substr(dot + 1), letter) &&
         (letter(w[dot - 1]) || digit(w[dot - 1]) || w[dot - 1] == '*' || w[dot - 1] == '_' || w[dot - 1] == '-');
}
/// How much a word is one of a command's: an option, a path, a pipe.
int commanding(const std::string& w) {
  static const Names joints{"|", "||", "&&", ">", ">>", "<", "2>&1", ".", "..", "2>", "&"};
  if (joints.contains(w)) return 3;
  if (w.size() > 1 && w[0] == '-' && (letter(w[1]) || (w[1] == '-' && w.size() > 2 && letter(w[2])))) return 3;
  if (w.size() >= 2 && w.size() <= 3 && w[0] == '/' && std::ranges::all_of(w.substr(1), letter)) return 3;
  if (w.find("://") != std::string::npos || w.find('@') != std::string::npos) return 0; // an address says nothing of what is to be done with it
  if (w.starts_with("./") || w.starts_with("../") || w.starts_with("~/") || w.find('\\') != std::string::npos || (w[0] == '/' && w.size() > 3)) return 2;
  if (w.size() > 1 && letter(w[0]) && w[1] == ':' && (w.size() == 2 || w[2] == '/')) return 2;
  if (w.find('*') != std::string::npos || ends_as_a_file(w) || (std::ranges::count(w, '.') == 3 && std::ranges::all_of(w, [](char c) { return digit(c) || c == '.'; }))) return 2;
  if (w.size() > 1 && ((w[0] == '$' && letter(w[1])) || (w[0] == '%' && w.back() == '%' && w.size() > 2))) return 2;
  if (const std::size_t is = w.find('='); is != std::string::npos && is > 0 && std::ranges::all_of(w.substr(0, is), [](char c) { return letter(c) || digit(c) || c == '_'; })) return 2;
  return w.find('/') != std::string::npos ? 1 : 0;
}
/// How much it is one of a sentence's.
int telling(const std::string& w, bool last) {
  std::string bare = small(w);
  int counts = 0;
  if (last && bare.size() > 1 && (bare.back() == '?' || bare.back() == '!')) counts += 2;
  while (!bare.empty() && std::string_view(".,;:!?)\"").contains(bare.back())) {
    if ((bare.back() == ',' || bare.back() == ';' || bare.back() == ':') && bare.size() > 2) ++counts;
    bare.pop_back();
  }
  if (last && counts == 0 && bare.size() > 2 && w.back() == '.' && std::ranges::all_of(bare, letter)) ++counts;
  while (!bare.empty() && (bare.front() == '(' || bare.front() == '"')) bare.erase(0, 1);
  if (w == "I" || w.starts_with("I'")) return counts + 2;
  for (const char* curly : {"\xe2\x80\x99", "\xe2\x80\x98"}) // "doesn’t", as a phone and Word write it
    if (const std::size_t at = bare.find(curly); at != std::string::npos) bare.replace(at, 3, "'");
  if (said_of.contains(bare)) return counts + 2;
  if (const std::size_t at = bare.find('\''); at != std::string::npos && at > 0 && at + 1 < bare.size() && letter(bare[at - 1]) && letter(bare[at + 1])) return counts + 2; // "it's", "ada's"
  return counts + small_words.contains(bare);
}
} // namespace

bool is_a_shells(const std::string& word) { return shells_own.contains(word); }

bool is_a_cmdlet(const std::string& word) {
  static const Names verbs{"add", "clear", "compare", "compress", "convert", "convertfrom", "convertto", "copy", "disable", "enable", "enter", "expand", "export", "find", "foreach", "format", "get", "import", "install", "invoke",
                           "join", "measure", "move", "new", "out", "read", "register", "remove", "rename", "resolve", "restart", "select", "set", "show", "sort", "split", "start", "stop", "test", "unblock", "uninstall",
                           "unregister", "update", "wait", "where", "write"};
  const std::size_t dash = word.find('-');
  return dash != std::string::npos && dash + 1 < word.size() && verbs.contains(small(word.substr(0, dash))) && word[0] >= 'A' && word[0] <= 'Z' && word[dash + 1] >= 'A' && word[dash + 1] <= 'Z' &&
         std::ranges::all_of(word.substr(dash + 1), [](char c) { return letter(c) || digit(c); });
}

bool is_of_every_day(const std::string& word) { return of_every_day.contains(word) || beside_ours.contains(word); }

bool is_said_alone(const std::string& word) {
  static const Names more{"agreed", "awesome", "cool", "done", "exactly", "fine", "good", "great", "hello", "hey", "hi", "hm", "hmm", "indeed", "nice", "nope", "ok", "okay", "perfect", "right", "sorry", "sure", "true", "well", "wow", "yeah", "yep", "yup"};
  return is_of_every_day(word) || small_words.contains(word) || said_of.contains(word) || more.contains(word);
}

bool is_for_a_shell(const std::string& line, const std::function<bool(const std::string&)>& program) {
  if (line.find('\n') != std::string::npos) return false; // what is pasted is somebody's words, and never several lines to be run
  const std::vector<Word> words = words_of(line);
  if (words.empty() || words.front().quoted) return false;
  const std::string& first = words.front().text;
  // What stands in quotes is a value, whatever it says: git commit -m "it does not work".
  int commands = 0, tells = 0;
  for (std::size_t i = 1; i < words.size(); ++i)
    if (!words[i].quoted) commands += commanding(words[i].text), tells += telling(words[i].text, i + 1 == words.size());
  const int counts = commands - tells;

  if (is_a_cmdlet(first)) return counts > -2;
  if (first.starts_with(".\\") || first.starts_with("./") || first.starts_with("..\\") || first.starts_with("../") || first.starts_with("~/") || first.starts_with("$env:")) return counts > -2;
  for (const char* end : {".exe", ".cmd", ".bat", ".ps1", ".sh"})
    if (small(first).ends_with(end) && first.size() > 4) return counts > -2;
  if (first[0] >= 'A' && first[0] <= 'Z') return false; // so a sentence begins, and no command
  if (shells_own.contains(first)) return counts > -2;
  if (of_every_day.contains(first)) {
    if (words.size() == 1) return alone.contains(first);
    if (goes_with(first, words[1].text)) return counts > ((first == "make" || first == "claude") && words.size() > 2 ? 1 : -1);
    if (first == "kill" && words.size() == 2 && std::ranges::all_of(words[1].text, digit)) return true;
    if (words.size() == 2 && of_a_program.contains(first) && (shells_own.contains(words[1].text) || (program && !of_every_day.contains(words[1].text) && program(words[1].text)))) return true;
    return of_a_file.contains(first) ? counts >= 2 : tells ? counts >= 5 : counts >= 3; // "compare a.md with b.md" has one word too many for a command
  }
  // One that is on this PC and that nobody here has heard of.
  return program && std::ranges::all_of(first, [](char c) { return letter(c) || digit(c) || c == '-' || c == '_' || c == '.' || c == '+'; }) && letter(first[0]) && counts > -1 && program(first);
}

} // namespace terminal
