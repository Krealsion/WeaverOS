#include "room_git.hpp"
#include "errand.hpp"
#include "line_words.hpp"

#include <names.hpp>
#include <small.hpp>

#include <algorithm>
#include <chrono>
#include <set>
#include <thread>

namespace terminal::practice {

namespace {
namespace fs = std::filesystem;
using living::path_of;
using living::utf8;
using zen::Kept;

std::string text_at(const Kept& in, const char* name) {
  const Kept* v = in.find(name);
  return v && v->as_text() ? *v->as_text() : std::string{};
}
std::set<std::string> names_at(const Kept& in, const char* name) {
  std::set<std::string> out;
  if (const Kept* v = in.find(name); v && v->list())
    for (const Kept& each : *v->list())
      if (each.as_text()) out.insert(*each.as_text());
  return out;
}
std::vector<std::string> rows_in(const std::string& words) {
  std::vector<std::string> out;
  for (std::size_t at = 0; at < words.size();) {
    const std::size_t end = std::min(words.find('\n', at), words.size());
    if (end > at) out.push_back(words.substr(at, end - at));
    at = end + 1;
  }
  return out;
}
} // namespace

Said git(const fs::path& program, const std::vector<std::string>& words, const fs::path& folder, double seconds) {
  Errand errand("git", start_of(program, words), folder);
  const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
  Said out;
  const auto hear = [&] {
    for (const std::string& row : errand.said()) out.words += (out.words.empty() ? "" : "\n") + row;
  };
  for (;;) {
    hear();
    if (const auto code = errand.ended()) return hear(), out.ok = *code == 0, out;
    if (std::chrono::steady_clock::now() > end) return out.words += "\n(git was not done after some seconds)", out;
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
  }
}

fs::path git_of_this_pc(std::string* why) {
  const Found found = find_program("git --version", fs::path());
  const std::vector<Word> words = words_of(utf8(fs::path(found.line)));
  const fs::path program = words.empty() ? fs::path() : path_of(words.front().text);
  if (program.empty()) return *why = "this is played with Git, and it is not on this PC. `needs git` gets it", fs::path();
  if (!small(utf8(program)).contains("\\program files")) return *why = "this is played with Git, and yours lies where a practice room cannot reach it: in " + utf8(program.parent_path()), fs::path();
  return program;
}

std::string laid_out(const fs::path& program, const fs::path& bundle, const fs::path& folder) {
  // None of the person's own settings and hooks has a part in it.
  const Said made = git(program, {"-c", "core.autocrlf=false", "-c", "core.hooksPath=/dev/null", "-c", "init.templateDir=", "clone", "-q", "--template=", utf8(bundle), "."}, folder);
  if (!made.ok) return "the repository of this room could not be laid out: " + made.words;
  (void)git(program, {"remote", "remove", "origin"}, folder);
  return {};
}

std::vector<std::pair<std::string, std::string>> surroundings_of_git(const fs::path& in) {
  return {{"GIT_CONFIG_NOSYSTEM", "1"}, {"GIT_CONFIG_GLOBAL", utf8(in / "git.txt")}, {"GIT_TERMINAL_PROMPT", "0"}, {"GIT_PAGER", ""}, {"LC_ALL", "C"},
          {"GIT_AUTHOR_DATE", "2026-05-08T18:00:00+0200"}, {"GIT_COMMITTER_DATE", "2026-05-08T18:00:00+0200"}};
}

bool begins_with_git(const std::string& line) {
  const std::string all = trimmed(line);
  return all == "git" || all.starts_with("git ");
}

std::vector<std::string> words_of_shell(const std::string& line, std::string* why) {
  std::vector<std::string> out;
  std::string now;
  char quote = 0;
  bool begun = false;
  for (const char c : trimmed(line)) {
    if (quote) {
      if (c == quote) quote = 0;
      else now += c;
    } else if (c == '"' || c == '\'') quote = c, begun = true;
    else if (c == ' ' || c == '\t') {
      if (begun) out.push_back(std::exchange(now, {})), begun = false;
    } else if (std::string_view("|&;<>`$\n").contains(c)) return *why = "one line of git is run in a practice room, and nothing beside it: `" + std::string(1, c) + "` would be more", std::vector<std::string>{};
    else now += c, begun = true;
  }
  if (quote) return *why = "a quote is opened and not closed", std::vector<std::string>{};
  if (begun) out.push_back(now);
  if (!out.empty()) out.erase(out.begin()); // "git"
  return out;
}

std::optional<bool> is_so(const Kept& one, const fs::path& program, const fs::path& folder, const std::string& began) {
  const auto ask = [&](std::vector<std::string> words) {
    words.insert(words.begin(), {"--no-optional-locks", "-c", "core.quotepath=false"});
    return git(program, words, folder);
  };
  if (const std::string as = text_at(one, "as"), file = text_at(one, "file"); !as.empty() && !file.empty()) {
    std::error_code none;
    return fs::is_regular_file(folder / path_of(file), none) && ask({"diff", "--quiet", "--no-ext-diff", "--ignore-cr-at-eol", as, "--", file}).ok;
  }
  if (one.find("changed")) {
    const Said said = ask({"status", "--porcelain", "--untracked-files=all", "--no-renames"});
    std::set<std::string> is;
    for (const std::string& row : rows_in(said.words))
      if (row.size() > 3) is.insert(row.substr(3));
    return said.ok && is == names_at(one, "changed");
  }
  if (const Kept* many = one.find("commits"); many && many->as_number()) {
    if (began.empty() || !ask({"merge-base", "--is-ancestor", began, "HEAD"}).ok) return false; // what was there is there still
    const std::string since = began + "..HEAD";
    const std::vector<std::string> commits = rows_in(ask({"rev-list", since}).words);
    if (double(commits.size()) != *many->as_number()) return false;
    const std::vector<std::string> all = rows_in(ask({"log", "--name-only", "--format=", "--no-renames", since}).words);
    const std::set<std::string> in(all.begin(), all.end()), has = names_at(one, "has"), without = names_at(one, "not");
    if (!std::ranges::includes(in, has) || std::ranges::any_of(without, [&](const std::string& each) { return in.contains(each); })) return false;
    const Kept* why = one.find("why");
    return !why || !why->as_bool().value_or(false) || std::ranges::all_of(commits, [&](const std::string& each) {
      return !trimmed(ask({"log", "-1", "--format=%s", each}).words).empty() && !trimmed(ask({"log", "-1", "--format=%b", each}).words).empty();
    });
  }
  return std::nullopt;
}

} // namespace terminal::practice
