#include "help_book.hpp"
#include "actions.hpp"
#include "line_words.hpp"

#include <zengine/assets.hpp>
#include <zengine/kept.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>

namespace terminal {

using zen::Kept;
using zen::Key;
namespace fs = std::filesystem;

namespace {
constexpr std::uintmax_t most_file = 1u << 20;

std::string clean(const std::string& s, bool lines = false) { return harmless(zen::detail::whole_text(s.substr(0, 8000)), lines); }
std::string text(const Kept& in, const char* name, bool lines = false) {
  const Kept* v = in.find(name);
  return v && v->as_text() ? clean(*v->as_text(), lines) : std::string{};
}
const Kept::List& list(const Kept& in, const char* name) {
  static const Kept::List none;
  const Kept* v = in.find(name);
  return v && v->list() ? *v->list() : none;
}
std::vector<std::string> texts(const Kept& in, const char* name) {
  std::vector<std::string> out;
  for (const Kept& each : list(in, name))
    if (each.as_text()) out.push_back(clean(*each.as_text()));
  return out;
}
std::optional<Kept> read_json(const fs::path& file) {
  std::error_code none;
  if (const auto size = fs::file_size(file, none); none || size > most_file) return std::nullopt;
  std::ifstream in(file, std::ios::binary);
  std::string all(std::istreambuf_iterator<char>(in), {});
  if (all.starts_with("\xef\xbb\xbf")) all.erase(0, 3);
  auto out = Kept::from_text(all);
  return out && out->map() ? out : std::nullopt;
}
HelpStep step_of(const Kept& s) {
  HelpStep out{text(s, "say"), text(s, "type"), text(s, "press"), text(s, "look"), text(s, "at"), text(s, "answer"), text(s, "real"), text(s, "so"), text(s, "drag"), text(s, "to"), texts(s, "shows"), texts(s, "asks"), {}};
  for (const Kept& p : list(s, "parts"))
    if (HelpPart one{text(p, "of"), text(p, "is"), text(p, "in")}; !one.of.empty() && !one.is.empty()) out.parts.push_back(std::move(one));
  return out;
}
/// One thing that has to be so, as a sentence.
std::string goal_of(const Kept& g) {
  if (const std::string says = text(g, "is"); !says.empty()) return says;
  if (const std::string at = text(g, "there"); !at.empty()) return at + " is there";
  if (const std::string at = text(g, "gone"); !at.empty()) return at + " is there no more";
  if (const std::string at = text(g, "file"); !at.empty()) return at + " has \"" + text(g, "has") + "\" in it";
  if (const std::string line = text(g, "says"); !line.empty()) return "`" + line + "` says " + text(g, "has");
  return "something that this terminal cannot tell yet";
}
std::string whole_file_name(const fs::path& p) { return zen::detail::utf8(p.stem()); }
/// The words of some text, small, for finding.
std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> out(1);
  for (const char c : small(s))
    if (std::isalnum(std::uint8_t(c)) || std::uint8_t(c) >= 0x80) out.back() += c;
    else if (!out.back().empty()) out.emplace_back();
  if (out.back().empty()) out.pop_back();
  return out;
}
} // namespace

HelpBook HelpBook::read(const fs::path& folder) {
  HelpBook out;
  const auto each_of = [&](const char* in, auto what) {
    std::error_code none;
    std::vector<fs::path> files;
    for (fs::recursive_directory_iterator it(folder / in, none), end; !none && it != end; it.increment(none))
      if (it->path().extension() == ".json") files.push_back(it->path());
    std::ranges::sort(files);
    for (const fs::path& file : files)
      if (const auto all = read_json(file)) what(*all, file);
      else out.troubles.push_back(zen::detail::utf8(file.lexically_relative(folder)) + " cannot be read");
  };
  each_of("tasks", [&](const Kept& all, const fs::path& file) {
    Quest q;
    q.id = whole_file_name(file), q.file = file;
    q.title = text(all, "title"), q.use = text(all, "for"), q.wish = text(all, "wish"), q.goal = text(all, "goal"), q.know = text(all, "know"), q.waits = text(all, "waits");
    q.find = texts(all, "find"), q.hints = texts(all, "hints"), q.then = texts(all, "then");
    if (const Kept* room = all.find("room"); room && room->map()) q.plays = texts(*room, "plays");
    for (const Kept& g : list(all, "done"))
      if (g.map()) q.goals.push_back(goal_of(g));
    for (const Kept& s : list(all, "steps"))
      if (s.map()) q.steps.push_back(step_of(s));
    for (const Kept& w : list(all, "ways"))
      if (w.map()) {
        Quest::Way way{text(w, "say"), {}};
        for (const Kept& l : list(w, "lines")) {
          HelpStep step = l.map() ? step_of(l) : HelpStep{};
          if (l.as_text()) step.type = clean(*l.as_text());
          way.steps.push_back(std::move(step));
        }
        q.ways.push_back(std::move(way));
      }
    if (const Kept* m = all.find("minutes")) q.minutes = int(m->as_whole().value_or(0));
    if (const Kept* t = all.find("tool"); t && t->map())
      if (Quest::Tool tool{text(*t, "name"), text(*t, "line"), text(*t, "is"), text(*t, "blank")}; !tool.name.empty() && !tool.line.empty()) q.tool = std::move(tool);
    if (q.title.empty()) return out.troubles.push_back(q.id + ".json has no title");
    out.quests[q.id] = std::move(q);
  });
  each_of("words", [&](const Kept& all, const fs::path& file) {
    HelpEntry e;
    e.use = text(all, "for"), e.find = texts(all, "find");
    if (const Kept* parts = all.find("parts"); parts && parts->map()) {
      for (const auto& [name, is] : *parts->map()) {
        if (is.as_text()) e.parts[name] = clean(*is.as_text());
        else if (is.map()) {
          e.parts[name] = text(is, "is");
          if (const std::string none = text(is, "without"); !none.empty()) e.without[name] = none;
        }
      }
    }
    e.changes = text(all, "changes");
    if (const Kept* comes = all.find("comes"); comes && comes->map()) e.comes.push_back(step_of(*comes));
    for (const Kept& s : list(all, "comes"))
      if (s.map()) e.comes.push_back(step_of(s));
    for (const Kept& s : list(all, "wrong"))
      if (s.map()) e.wrong.push_back(step_of(s));
    if (const Kept* beside = all.find(all.find("see") ? "see" : "beside"); beside && beside->map())
      for (const auto& [name, is] : *beside->map())
        if (is.as_text()) e.beside.emplace_back(name, clean(*is.as_text()));
    std::string word = text(all, "word");
    if (word.empty()) word = whole_file_name(file);
    out.words[word] = std::move(e);
  });
  if (const auto all = read_json(folder / "book.json"))
    for (const Kept& d : list(*all, "shelves"))
      if (d.map()) out.doors.push_back({text(d, "id"), text(d, "title"), text(d, "says"), texts(d, "quests"), texts(d, "words"), texts(d, "keys"), texts(d, "later")});
  if (out.doors.empty() && !out.quests.empty()) {
    if (fs::exists(folder / "book.json")) out.troubles.push_back("book.json has no shelves");
    HelpDoor all{"all", "What there is", "", {}, {}, {}, {}};
    for (const auto& [id, _] : out.quests) all.quests.push_back(id);
    out.doors.push_back(std::move(all));
  }
  return out;
}
const Quest* HelpBook::quest(const std::string& id) const {
  const auto at = quests.find(id);
  return at == quests.end() ? nullptr : &at->second;
}
const HelpEntry* HelpBook::entry(const std::string& word) const {
  const auto at = words.find(word);
  return at == words.end() ? nullptr : &at->second;
}
std::vector<const Quest*> HelpBook::with(const std::string& word) const {
  std::vector<const Quest*> out;
  for (const auto& [_, q] : quests)
    if (q.waits.empty() && std::ranges::any_of(q.steps, [&](const HelpStep& s) { const Command* c = command_of(s.type); return c && c->word == word; })) out.push_back(&q);
  return out;
}

std::vector<FoundInHelp> find_in(const HelpBook& book, const std::string& typed) {
  const std::vector<std::string> wanted = split(typed);
  std::vector<FoundInHelp> out;
  if (wanted.empty()) return out;
  // How much each kind of its words counts, the title most. 0 when one of those that were typed stands nowhere.
  const auto count = [&](std::initializer_list<std::pair<std::string, int>> in) {
    int all = 0;
    for (const std::string& w : wanted) {
      int best = 0;
      for (const auto& [words, counts] : in)
        for (const std::string& each : split(words))
          if (each.starts_with(w)) best = std::max(best, counts + (each == w));
      if (best == 0) return 0;
      all += best;
    }
    return all;
  };
  const auto joined = [](const std::vector<std::string>& all) {
    std::string s;
    for (const std::string& each : all) s += each + " ";
    return s;
  };
  for (const auto& [id, q] : book.quests) {
    if (!q.waits.empty()) continue;
    std::string steps;
    for (const HelpStep& s : q.steps) steps += s.say + " " + s.type + " ";
    if (const int n = count({{q.title, 20}, {joined(q.find), 16}, {q.goal, 10}, {q.wish + " " + q.use, 8}, {steps, 4}})) out.push_back({FoundInHelp::Is::Quest, id, q.title, q.wish.empty() ? q.use : q.wish, n + 2});
  }
  for (const Command& c : commands()) {
    const HelpEntry* e = book.entry(c.word);
    if (const int n = count({{c.word, 20}, {e ? joined(e->find) : "", 14}, {c.help, 8}, {e ? e->use : "", 5}})) out.push_back({FoundInHelp::Is::Word, c.word, c.word, c.help, n});
  }
  for (const Action& a : actions())
    if (const int n = count({{a.name, 16}, {a.other, 12}, {a.says, 7}})) out.push_back({FoundInHelp::Is::Key, a.id, a.name, a.says, n});
  std::ranges::stable_sort(out, std::greater{}, &FoundInHelp::counts);
  return out;
}

const Command* command_of(const std::string& line) {
  const std::vector<Word> words = words_of(line);
  if (words.empty() || words[0].quoted) return nullptr;
  if (words.size() > 1)
    if (const Command* two = command_named(words[0].text + " " + words[1].text)) return two;
  return command_named(words[0].text);
}

std::string says_of(const Wants& w, const HelpEntry* e) {
  if (e)
    if (const auto at = e->parts.find(w.field); at != e->parts.end()) return at->second;
  switch (w.what) {
  case Wants::What::Word: return "One word, or several in \"quotes\".";
  case Wants::What::Rest: return "All that is left of the line, as you type it.";
  case Wants::What::Each: return "One word after the other, each for itself.";
  case Wants::What::Path: return "A file or a folder, from the folder the terminal works in, or its whole path.";
  case Wants::What::Place: return "A folder, by its path; or the word `back`.";
  case Wants::What::Number: return "A whole number" + (w.given.empty() ? std::string(".") : "; " + w.given + " when you leave it out.");
  case Wants::What::Flag: return "It counts when it is there, and takes nothing after it.";
  }
  return {};
}

std::vector<Told> parts_of(const std::string& line, const HelpStep* step, const HelpBook& book) {
  std::vector<Told> out;
  const auto put = [&](std::size_t from, std::size_t to, const std::string& is) {
    if (to > from && !is.empty() && std::ranges::none_of(out, [&](const Told& t) { return from < t.to && t.from < to; })) out.push_back({from, to, line.substr(from, to - from), is});
  };
  if (step)
    for (const HelpPart& p : step->parts)
      if (p.in.empty() || p.in == "type")
        if (const std::size_t at = line.find(p.of); at != std::string::npos) put(at, at + p.of.size(), p.is);
  if (const Command* c = command_of(line)) {
    const HelpEntry* e = book.entry(c->word);
    const std::vector<Word> words = words_of(line);
    const std::size_t of_it = c->word.contains(' ') ? 2 : 1;
    std::string first = c->help;
    if (!first.empty() && first[0] >= 'a' && first[0] <= 'z') first[0] = char(first[0] - 'a' + 'A');
    put(words[0].begin, words[of_it - 1].end, first + ".");
    std::vector<const Wants*> in_order;
    for (const Wants& w : c->wants)
      if (w.option.empty()) in_order.push_back(&w);
    std::size_t next = 0;
    for (std::size_t i = of_it; i < words.size(); ++i) {
      const auto option = std::ranges::find_if(c->wants, [&](const Wants& w) { return !w.option.empty() && w.option == words[i].text; });
      if (option != c->wants.end() && !words[i].quoted) {
        const bool with = option->what != Wants::What::Flag && i + 1 < words.size();
        put(words[i].begin, words[i + with].end, says_of(*option, e));
        i += with;
      } else if (next < in_order.size()) {
        const Wants& w = *in_order[next];
        const bool to_end = w.what == Wants::What::Rest;
        put(words[i].begin, to_end ? words.back().end : words[i].end, says_of(w, e));
        if (to_end) break;
        if (w.what != Wants::What::Each) ++next;
      }
    }
  }
  std::ranges::sort(out, {}, &Told::from);
  return out;
}
std::vector<Told> parts_of_shown(const std::string& shown, const HelpStep& step, const char* in) {
  std::vector<Told> out;
  for (const HelpPart& p : step.parts) {
    if (p.in.empty() ? step.type.find(p.of) != std::string::npos : p.in != in) continue; // it is the line's
    const std::size_t at = shown.find(p.of);
    if (at != std::string::npos && std::ranges::none_of(out, [&](const Told& t) { return at < t.to && t.from < at + p.of.size(); })) out.push_back({at, at + p.of.size(), p.of, p.is});
  }
  std::ranges::sort(out, {}, &Told::from);
  return out;
}

Filled filled_in(const std::string& line, const std::string& folder) {
  const std::size_t at = line.find(blank);
  if (at == std::string::npos) return {line, ""};
  std::string is = trimmed(folder);
  if (is.size() > 1 && is.front() == '"' && is.back() == '"') is = trimmed(is.substr(1, is.size() - 2));
  if (is.empty()) return {"", "Which folder? It wants the whole path of one that is there."};
  if (is.find_first_of("\"{}<>|*?\n") != std::string::npos) return {"", "A folder cannot have such a sign in its path here: \" { } < > | * ?"};
  if (is.starts_with("\\\\") || is.starts_with("//")) return {"", "This one is on another PC. It wants one of yours."};
  const fs::path to = zen::detail::path_of(is);
  if (!to.is_absolute()) return {"", "It wants the whole path, from the disk on."};
  std::error_code none;
  if (!fs::is_directory(to, none)) return {"", fs::exists(to, none) ? "That is no folder." : "There is no such folder."};
  // At a sign that would divide it, it stands in quotes.
  if (is.find_first_of(" \t;") != std::string::npos) is = "\"" + is + "\"";
  return {line.substr(0, at) + is + line.substr(at + std::string_view(blank).size()), ""};
}

std::vector<std::size_t> other_rows(const std::string& page, const std::string& came) {
  const auto rows = [](const std::string& s) {
    std::vector<std::string> out;
    for (std::size_t at = 0; at <= s.size();) {
      const std::size_t end = std::min(s.find('\n', at), s.size());
      out.push_back(trimmed(s.substr(at, end - at)));
      at = end + 1;
    }
    while (!out.empty() && out.back().empty()) out.pop_back();
    return out;
  };
  const std::vector<std::string> a = rows(page), b = rows(came);
  if (a.size() > 400 || b.size() > 400) return {};
  // The longest that both have in the same order; what is not in it is another row.
  std::vector<std::vector<int>> n(a.size() + 1, std::vector<int>(b.size() + 1));
  for (std::size_t i = a.size(); i-- > 0;)
    for (std::size_t j = b.size(); j-- > 0;) n[i][j] = a[i] == b[j] ? n[i + 1][j + 1] + 1 : std::max(n[i + 1][j], n[i][j + 1]);
  std::vector<std::size_t> out;
  for (std::size_t i = 0, j = 0; j < b.size();) {
    if (i < a.size() && a[i] == b[j]) ++i, ++j;
    else if (i < a.size() && n[i + 1][j] >= n[i][j + 1]) ++i;
    else out.push_back(j++);
  }
  return out;
}

bool Typing::takes(const Stroke& s) {
  const auto before = [&](std::size_t at) {
    while (at > 0 && (std::uint8_t(text[--at]) & 0xC0) == 0x80) {}
    return at;
  };
  const auto after = [&](std::size_t at) {
    if (at < text.size()) ++at;
    while (at < text.size() && (std::uint8_t(text[at]) & 0xC0) == 0x80) ++at;
    return at;
  };
  caret = std::min(caret, text.size());
  std::string words = !s.pasted.empty() ? s.pasted : s.ctrl != s.alt ? "" : s.typed; // Ctrl and Alt together write a sign on many keyboards
  std::erase_if(words, [](char c) { return std::uint8_t(c) < 0x20; });
  if (!words.empty()) return text.insert(caret, words), caret += words.size(), true;
  switch (s.key) {
  case Key::Left: return caret = s.ctrl ? (caret ? text.rfind(' ', caret >= 2 ? caret - 2 : 0) + 1 : 0) : before(caret), true;
  case Key::Right: return caret = s.ctrl ? std::min(text.size(), text.find(' ', caret) == std::string::npos ? text.size() : text.find(' ', caret) + 1) : after(caret), true;
  case Key::Home: return caret = 0, true;
  case Key::End: return caret = text.size(), true;
  case Key::Backspace: {
    const std::size_t from = before(caret);
    return text.erase(from, caret - from), caret = from, true;
  }
  case Key::Delete: return text.erase(caret, after(caret) - caret), true;
  default: return false;
  }
}

bool Known::has(const std::string& quest) const { return std::ranges::any_of(did, [&](const Did& d) { return d.quest == quest; }); }
Known Known::read(const fs::path& file) {
  Known out;
  if (const auto all = read_json(file)) {
    if (const Kept* told = all->find("told_of_rooms")) out.told_of_rooms = told->as_bool().value_or(false);
    for (const Kept& d : list(*all, "did"))
      if (Did one{text(d, "quest"), text(d, "title"), text(d, "know"), text(d, "at"), text(d, "tool")}; !one.quest.empty()) out.did.push_back(std::move(one));
  }
  return out;
}
std::string Known::to_text() const {
  Kept all(Kept::Map{});
  all["form"] = std::int64_t(1), all["told_of_rooms"] = told_of_rooms;
  Kept rows(Kept::List{});
  for (const Did& d : did) {
    Kept one(Kept::Map{});
    one["quest"] = d.quest, one["title"] = d.title, one["know"] = d.know, one["at"] = d.at, one["tool"] = d.tool;
    rows.push(std::move(one));
  }
  all["did"] = std::move(rows);
  return all.to_text() + "\n";
}

} // namespace terminal
