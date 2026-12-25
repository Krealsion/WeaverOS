#include "alias_word.hpp"
#include "line_words.hpp"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>

namespace terminal {

namespace {
using What = AliasWish::What;
constexpr const char* form = "alias <name> = <line>";

AliasPlan no(AliasPlan p, std::string why, std::string right = {}) {
  p.wrong = std::move(why), p.right = std::move(right), p.near = false;
  return p;
}
/// The same, where `right` is a whole line: Tab puts it in.
AliasPlan nearly(AliasPlan p, std::string why, std::string right) {
  p = no(std::move(p), std::move(why), std::move(right)), p.near = true;
  return p;
}
bool digit(char c) { return c >= '0' && c <= '9'; }

/// `name = line` as a file's row is read, or nothing, and `wrong` says why.
std::optional<Aliases::Row> row_from(const std::string& name, const std::string& line, std::string* wrong = nullptr) {
  Aliases one;
  one.add(name + " = " + line, "", false);
  if (!one.rows().empty()) return one.rows().front();
  if (wrong && !one.complaints().empty()) *wrong = one.complaints().front().substr(one.complaints().front().find(": ") + 2);
  return std::nullopt;
}
std::string named(const Aliases::Row& r) { return (r.key ? "key " : "") + r.phrase; }

/// "Ctrl+L", "f5": a key, where somebody left out the word for it.
bool like_a_key(const std::string& name) {
  const std::string s = small(name);
  return s.starts_with("ctrl+") || s.starts_with("alt+") || s.starts_with("shift+") || s.starts_with("strg+") ||
         (s.size() > 1 && s.size() < 4 && s[0] == 'f' && std::ranges::all_of(s.substr(1), digit));
}
/// The name of a key's row as the window knows that key.
std::string key_name(const std::string& key, const Around& a) {
  const std::string is = a.key ? a.key(key).name : "";
  return is.empty() ? key : is;
}

/// The row that somebody means: by its whole phrase, or by the words before its places, or a key by itself.
const Aliases::Row* row_meant(const Aliases& all, const std::string& name, const Around& a) {
  const std::string plain = small(name).starts_with("key ") ? trimmed(name.substr(4)) : name;
  if (const Aliases::Row* r = all.for_key(key_name(plain, a)); r && (plain != name || like_a_key(name))) return r;
  const auto same = row_from(name, "x");
  for (const Aliases::Row& r : all.rows())
    if (same && Aliases::same_phrase(r, *same)) return &r;
  const Aliases::Row* only = nullptr;
  for (const Aliases::Row& r : all.rows())
    if (const std::size_t place = r.phrase.find(" {"); !r.key && place != std::string::npos && small(r.phrase.substr(0, place)) == small(trimmed(name))) {
      if (only) return nullptr; // two of them: which is for the person to say
      only = &r;
    }
  return only;
}

/// A session, programs and a desk: what is wrong with a line even so is wrong with it on any day.
Around with_all_there(const Around& a, const Aliases& aliases) {
  Around out;
  out.aliases = &aliases;
  out.standing = {true, a.standing.name.empty() ? "you" : a.standing.name, "", 1};
  out.prose_to = "somebody", out.folder = a.folder, out.key = a.key;
  out.find = [](const std::string& command) { return Found{std::filesystem::path(command).native(), {}, {}}; };
  out.desk = [] { return Found{std::filesystem::path("desk").native(), {}, {}}; };
  return out;
}
/// The phrase as somebody would type it: each place with this in it, or with its own name.
std::string as_said(const Aliases::Row& r, const char* in_places) {
  std::string out;
  for (const Word& w : words_of(r.phrase)) out += (out.empty() ? "" : " ") + (in_places && (Aliases::takes_one(small(w.text)) || Aliases::takes_rest(small(w.text))) ? in_places : w.text);
  return out;
}
/// What a row's line comes down to now, as the row under that line has it.
std::string comes_to(const Aliases::Row& r, const Around& a, const Aliases& aliases) {
  Around now = a;
  now.aliases = &aliases;
  Resolved is = resolve(r.key ? r.line : as_said(r, nullptr), now);
  if (!is.acts() && is.kind != Resolved::Kind::Waiting && r.phrase.contains('{')) is = resolve(as_said(r, "1"), now); // where a number has to stand
  const Row row = row_of(is);
  return is.acts() ? "it comes to: " + row.does : is.kind == Resolved::Kind::Waiting ? "" : "just now it could do nothing: " + row.does;
}

/// `$1` and the like, as shells have them: the name and the line with places in it instead. Nothing, when there is none.
bool with_places(std::string& name, std::string& line) {
  std::string out, places;
  bool any = false;
  for (std::size_t i = 0; i < line.size(); ++i) {
    const char next = i + 1 < line.size() ? line[i + 1] : ' ';
    if (line[i] != '$' || !(digit(next) || next == '@' || next == '*')) { out += line[i]; continue; }
    any = true, ++i;
    const std::string place = next == '@' || next == '*' ? "{rest...}" : std::string("{") + char('a' + std::max(0, next - '1')) + "}";
    if (!places.contains(place)) places += " " + place;
    out += place;
  }
  if (any && !name.contains('{')) name += places;
  line = out;
  return any;
}

AliasPlan plan_to_put(AliasPlan p, const Around& a, const Aliases& all) {
  std::string &name = p.wish.name, &line = p.wish.line;
  if (name.empty()) return no(std::move(p), "it has no name yet: that stands before the =", form);
  if (name.contains('\n') || line.contains('\n')) return no(std::move(p), "an alias is one line, and this is more");
  for (const std::string& each : {name, line})
    if (std::string seen = each; std::erase(seen, '\t'), harmless(seen) != seen) return no(std::move(p), "there is something in it that cannot be seen: " + harmless(each));
  if (name.front() == '#') return no(std::move(p), "a row that begins with # is a remark in that file, and does nothing", "alias " + trimmed(name.substr(1)) + " = " + line);
  if (name.contains('"')) return no(std::move(p), "a name has no quotes in it; it may be several words", form);
  if (name.front() == '>') return no(std::move(p), "what begins with > is a letter, so that name would never be heard", form);
  if (like_a_key(name)) return nearly(std::move(p), "a key has the word `key` before it", "alias key " + key_name(name, a) + " = " + line);
  if (line.empty()) {
    const Aliases::Row* is = row_meant(all, name, a);
    return is && is->own ? nearly(std::move(p), "there is nothing after the =, and nothing is taken out by that", "alias drop " + named(*is)) : no(std::move(p), "there is nothing after the = yet", "alias " + name + " = <line>");
  }
  const bool prose = line.front() == '>';
  if (!prose && line.size() > 2 && (line.front() == '"' || line.front() == '\'') && line.back() == line.front() && line.find(line.front(), 1) == line.size() - 1)
    return nearly(std::move(p), "the line stands there without quotes around it", "alias " + name + " = " + trimmed(line.substr(1, line.size() - 2)));
  if (!prose) {
    for (std::size_t i = line.find("$r"); i != std::string::npos; i = line.find("$r", i + 2))
      if (i + 2 < line.size() && digit(line[i + 2])) return no(std::move(p), "$r" + std::string(1, line[i + 2]) + " is an answer of now, and will be another the next time", "a place for it, such as {n}, which is asked for each time");
    std::string its = name, new_line = line;
    if (with_places(its, new_line)) return nearly(std::move(p), "a place is written {a} here, in the name and in the line", "alias " + its + " = " + new_line);
  }

  std::string why;
  auto row = row_from(name, line, &why);
  if (!row) return no(std::move(p), why, form);
  row->from = "aliases.txt";
  if (row->key) {
    if (row->phrase.empty()) return no(std::move(p), "which key?", "alias key Ctrl+L = " + line);
    const Around::KeyIs key = a.key ? a.key(row->phrase) : Around::KeyIs{row->phrase, small(row->phrase).starts_with("ctrl+") ? "" : "a key for a line begins with Ctrl", ""};
    if (!key.wrong.empty()) return no(std::move(p), key.wrong, "alias key Ctrl+L = " + line);
    row->phrase = key.name, name = "key " + key.name, why = key.now;
    if (row->line.contains('{') && !prose)
      if (const std::size_t open = line.find('{'); line.find('}', open) != std::string::npos) return no(std::move(p), "a key brings no words with it, so " + line.substr(open, line.find('}', open) - open + 1) + " would stay as it is");
  } else {
    const std::vector<Word> words = words_of(name);
    const std::string first = small(words.front().text);
    if (is_reserved(first) || usual(first) != first) return nearly(std::move(p), "'" + first + "' is a word of WeaverOS's own, and stays that", "alias my-" + name + " = " + line);
    if (Aliases::takes_one(first) || Aliases::takes_rest(first)) return no(std::move(p), "that would take every line you type: it wants a word of its own first", "alias tell " + name + " = " + line);
    std::vector<std::string> places;
    const std::string its = small(line);
    for (const std::string& w : row->words) {
      const bool place = Aliases::takes_one(w) || Aliases::takes_rest(w);
      if (!place && w.find_first_of("{}") != std::string::npos) return no(std::move(p), "a place stands by itself, with a space on both sides: {who}", form);
      if (!place) continue;
      if (std::ranges::find(places, w) != places.end()) return no(std::move(p), "two of its places are called " + w, form);
      if (!its.contains(w)) return no(std::move(p), w + " stands in the name and not in the line, so what one types there would be lost", "alias " + name + " = " + line + " " + w);
      places.push_back(w);
    }
    if (!prose)
      for (std::size_t open = its.find('{'); open != std::string::npos; open = its.find('{', open + 1)) {
        const std::size_t close = its.find('}', open);
        const std::string place = close == std::string::npos ? "" : its.substr(open, close - open + 1);
        if ((Aliases::takes_one(place) || Aliases::takes_rest(place)) && place.find_first_of(" \"$") == std::string::npos && std::ranges::find(places, place) == places.end())
          return nearly(std::move(p), place + " stands in the line and not in the name, so nobody could say what it is", "alias " + name + " " + place + " = " + line);
      }
  }

  for (const Aliases::Row& r : all.rows()) {
    if (!Aliases::same_phrase(r, *row) && !(r.key && row->key && small(r.phrase) == small(row->phrase))) continue;
    if (!r.own) return no(std::move(p), "'" + named(r) + "' is an alias of " + r.from + "'s already, and with two of them neither would do anything", "another name");
    if (!p.has.empty()) return no(std::move(p), "'" + named(r) + "' stands in aliases.txt twice already: one of them has to go, by your editor", "");
    p.has = r.line, p.from = r.from;
  }

  // As it would be, with a session and all else there.
  const Aliases then = all.with(*row);
  const Around any_day = with_all_there(a, then);
  const Resolved is = resolve(row->key ? line : as_said(*row, "1"), any_day);
  if (!row->key && (is.through.empty() || is.through.front() != row->phrase)) {
    const std::string other = is.through.empty() ? "something" : "'" + is.through.front() + "'";
    return no(std::move(p), other + " stands before it in aliases.txt and takes it, so this one would never be heard", "another name, or its row above that one, by your editor");
  }
  if (!is.acts() && is.kind != Resolved::Kind::Waiting) {
    if (is.wrong.ends_with("which is no command") || (row->key && is.kind == Resolved::Kind::Near)) {
      const Resolved alone = resolve(line, any_day);
      if (alone.kind == Resolved::Kind::Near) return nearly(std::move(p), alone.wrong, "alias " + name + " = " + alone.right);
      if (words_of(line).size() > 1) return nearly(std::move(p), "'" + line + "' is no command. A sentence, to whom you talk to here, begins with >", "alias " + name + " = > " + line);
    }
    return no(std::move(p), is.wrong, is.right);
  }
  if (row->key && is.prose && !prose) return nearly(std::move(p), "'" + line + "' is no command. A sentence, to whom you talk to here, begins with >", "alias " + name + " = > " + line);

  p.does = p.has.empty() ? "puts in your alias: " + name + " = " + line : p.has == line ? "changes nothing: that alias is there already" : "puts in your alias: " + name + " = " + line + "   in the place of: " + p.has;
  if (!why.empty()) p.does += "   (" + why + ")"; // what its key does until then
  p.then = comes_to(*row, a, then);
  return p;
}
} // namespace

AliasPlan alias_of(const std::string& typed, const Around& a) {
  const std::string words = trimmed(typed);
  AliasWish wish;
  if (words.empty()) return planned(wish, a);
  const std::string spaced = " " + words + " ";
  if (const std::size_t eq = spaced.find(" = "); eq != std::string::npos) {
    wish = {What::Put, trimmed(spaced.substr(0, eq + 1)), trimmed(spaced.substr(eq + 3))};
    return planned(std::move(wish), a);
  }
  const std::vector<Word> each = words_of(words);
  const std::string first = small(each.front().text), rest = each.size() > 1 ? trimmed(words.substr(each[1].begin)) : "";
  if (first == "drop" && !each.front().quoted) {
    wish = {What::Drop, rest, {}};
    return planned(std::move(wish), a);
  }
  if (const std::size_t eq = words.find('='); eq != std::string::npos) { // as shells have it: ll='ls -l'
    std::string line = trimmed(words.substr(eq + 1));
    if (line.size() > 1 && (line.front() == '"' || line.front() == '\'') && line.back() == line.front()) line = trimmed(line.substr(1, line.size() - 2));
    return nearly({}, "there is a space on both sides of the =", "alias " + trimmed(words.substr(0, eq)) + " = " + line);
  }
  static const Aliases none;
  const Aliases& all = a.aliases ? *a.aliases : none;
  if (!row_meant(all, words, a)) {
    if (first == "list" || first == "all" || first == "-l" || first == "show") return nearly({}, "`alias` alone lists them, and `alias <name>` shows one", rest.empty() ? "alias" : "alias " + rest);
    if (!rest.empty() && (first == "remove" || first == "delete" || first == "rm" || first == "del" || first == "off" || first == "-d")) return nearly({}, "an alias is taken out by `alias drop`", "alias drop " + rest);
    if (each.size() > 1 && is_reserved(each[1].text)) return nearly({}, "a = stands between the name and the line", "alias " + each.front().text + " = " + rest);
  }
  wish = {What::Show, words, {}};
  return planned(std::move(wish), a);
}

AliasPlan planned(AliasWish wish, const Around& a) {
  static const Aliases none;
  const Aliases& all = a.aliases ? *a.aliases : none;
  AliasPlan p;
  // The line of one may put in another, and that one's the next. Each is looked at more than once, so there is an end to it.
  thread_local int deep = 0;
  struct Deeper { Deeper() { ++deep; } ~Deeper() { --deep; } } const one;
  if (deep > 3) return no(std::move(p), "an alias that makes an alias, that makes another: that is one too many");
  p.wish = std::move(wish), p.wish.name = trimmed(p.wish.name), p.wish.line = trimmed(p.wish.line);
  switch (p.wish.what) {
  case What::List: p.does = "lists your aliases", p.then = "`alias tidy = move garden back` puts one in"; return p;
  case What::Put: return plan_to_put(std::move(p), a, all);
  default: break;
  }
  const bool drops = p.wish.what == What::Drop;
  if (p.wish.name.empty()) return no(std::move(p), "'alias drop' wants the name of one", "alias drop <name>");
  const Aliases::Row* is = row_meant(all, p.wish.name, a);
  if (!is) return no(std::move(p), "there is no alias '" + harmless(p.wish.name) + "'", drops ? "`alias` lists them" : "alias " + p.wish.name + " = <line>");
  p.wish.name = named(*is), p.has = is->line, p.from = is->from;
  if (!drops) return p.does = "shows your alias: " + p.wish.name + " = " + p.has, p.then = comes_to(*is, a, all), p;
  if (!is->own) return no(std::move(p), "'" + p.wish.name + "' is an alias of " + is->from + "'s, and goes with that file");
  if (std::ranges::count_if(all.rows(), [&](const Aliases::Row& r) { return r.own && Aliases::same_phrase(r, *is); }) > 1)
    return no(std::move(p), "'" + p.wish.name + "' stands in aliases.txt twice: which of them goes is for your editor");
  p.does = "takes out your alias: " + p.wish.name + " = " + p.has, p.then = "its line is said, so that you can put it back";
  return p;
}

std::string with_it_done(const std::string& file, const AliasPlan& p) {
  Aliases here;
  here.add(file, "aliases.txt", false);
  const auto wanted = row_from(p.wish.name, "x");
  const auto at = std::ranges::find_if(here.rows(), [&](const Aliases::Row& r) { return wanted && Aliases::same_phrase(r, *wanted); });
  std::string out = file;
  const std::string row = p.wish.name + " = " + p.wish.line;
  if (at != here.rows().end() && p.wish.what == What::Put) return out.replace(at->begin, at->end - at->begin, row);
  if (p.wish.what == What::Put) {
    const std::string end = file.contains("\r\n") || (file.empty() && std::filesystem::path::preferred_separator == '\\') ? "\r\n" : "\n";
    if (!out.empty() && out.back() != '\n' && out != "\xef\xbb\xbf") out += end;
    return out + row + end;
  }
  if (at == here.rows().end()) return out;
  // The whole row goes, with the spaces before it and its own end.
  std::size_t from = at->begin, to = std::min(file.find('\n', at->end), file.size() - 1) + 1;
  while (from > 0 && (file[from - 1] == ' ' || file[from - 1] == '\t')) --from;
  return out.erase(from, to - from);
}

AliasDone carry_out(const AliasPlan& p, const std::filesystem::path& file, bool (*write)(const std::filesystem::path&, const std::string&)) {
  std::string text;
  if (std::ifstream in(file, std::ios::binary); in) text.assign(std::istreambuf_iterator<char>(in), {});
  else if (std::error_code none; std::filesystem::exists(file, none)) return {false, "aliases.txt cannot be read just now, so nothing was changed in it."};
  if (text.contains('\0') || text.starts_with("\xff\xfe") || text.starts_with("\xfe\xff")) return {false, "aliases.txt is written in another way than here (it wants UTF-8), so nothing was changed in it. Your editor can save it so."};
  Aliases here;
  here.add(text, "aliases.txt", false);
  const auto wanted = row_from(p.wish.name, "x");
  const auto is = std::ranges::find_if(here.rows(), [&](const Aliases::Row& r) { return wanted && Aliases::same_phrase(r, *wanted); });
  const std::string has = is == here.rows().end() ? "" : is->line;
  if (has != p.has) return {false, "aliases.txt was changed just now: '" + p.wish.name + "' is " + (has.empty() ? "not there" : "`" + has + "`") + ". Nothing was done; look once more."};
  const std::string made = with_it_done(text, p);
  if (made != text && !write(file, made)) return {false, "aliases.txt could not be written, and is as it was."};
  const std::string back = "`alias " + p.wish.name + " = " + p.has + "`";
  if (p.wish.what == What::Drop) return {true, "'" + p.wish.name + "' is taken out. " + back + " puts it back."};
  const bool key = p.wish.name.starts_with("key ");
  return {true, (key ? p.wish.name.substr(4) + " puts `" + p.wish.line + "` on your line now, and Enter does it." : "'" + p.wish.name + "' stands for `" + p.wish.line + "` now.") + (has.empty() || has == p.wish.line ? "" : " " + back + " has it as it was.")};
}

bool only_looks_at_aliases(const Resolved& r) { return r.kind == Resolved::Kind::Local && r.command && r.command->word == "alias" && (r.given[0] == "list" || r.given[0] == "show"); }

AliasDone done_by(const Resolved& r, const Around& a, const std::filesystem::path& file, bool (*write)(const std::filesystem::path&, const std::string&)) {
  const std::string& what = r.given[0];
  const AliasPlan p = planned({what == "list" ? What::List : what == "show" ? What::Show : what == "put" ? What::Put : What::Drop, r.given[1], r.given[2]}, a);
  if (!p.can()) return {false, p.wrong + "."}; // it was changed just now, or it would not have come this far
  return what == "list" || what == "show" ? AliasDone{true, said_of_aliases(p, a)} : carry_out(p, file, write);
}

std::string said_of_aliases(const AliasPlan& p, const Around& a) {
  static const Aliases none;
  const Aliases& all = a.aliases ? *a.aliases : none;
  if (p.wish.what == What::Show) {
    const Aliases::Row* is = row_meant(all, p.wish.name, a);
    if (!is) return "There is no alias '" + p.wish.name + "' now.";
    const std::string to = comes_to(*is, a, all);
    return named(*is) + " = " + is->line + (to.empty() ? "" : "\n  " + to) + "\n  " + (is->own ? "`alias drop " + named(*is) + "` takes it out." : "It came with " + is->from + ", and goes with that file.");
  }
  if (all.rows().empty()) return "You have none yet. `alias tidy = move garden back` puts one in: from then on `tidy` stands for that line. `alias drop tidy` takes it out.";
  std::size_t widest = 0;
  for (const Aliases::Row& r : all.rows()) widest = std::max(widest, named(r).size());
  widest = std::min<std::size_t>(widest, 32);
  std::string out, from;
  for (const bool own : {true, false})
    for (const Aliases::Row& r : all.rows()) {
      if (r.own != own) continue;
      if (!own && r.from != from) from = r.from, out += "from " + from + ":\n";
      out += std::format("{:<{}}  {}\n", named(r), widest, r.line);
    }
  return out + "`alias <name>` says more about one, and `alias drop <name>` takes one of yours out.";
}

} // namespace terminal
