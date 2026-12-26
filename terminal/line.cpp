#include "alias_word.hpp"
#include "for_a_shell.hpp"
#include "keys.hpp"
#include "line_words.hpp"
#include "shows.hpp"

#include <zen/serialize.hpp>
#include <zen/terminal/composer.hpp>
#include <zen/terminal/input_lex.hpp>
#include <options.hpp>
#include <zengine/assets.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <charconv>
#include <format>

namespace terminal {

namespace {
using Kind = Resolved::Kind;
constexpr const char* own_words[] = {"send", "ask"};
/// A letter longer than this is a file's work.
constexpr std::size_t most_text = 64 * 1024;
constexpr std::size_t most_aliases = 16;

bool space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

Resolved wrong(Resolved r, std::string why, std::string right = {}) {
  r.kind = Kind::Wrong, r.wrong = std::move(why), r.right = std::move(right);
  r.message.reset();
  return r;
}
/// The same, where `right` is the whole line that was meant: Tab puts it in.
Resolved nearly(Resolved r, std::string why, std::string right) {
  r = wrong(std::move(r), std::move(why), std::move(right));
  r.kind = Kind::Near;
  return r;
}

/// One letter too many, too few or another, or two that changed places.
bool one_away(const std::string& a, const std::string& b) {
  if (a.size() > b.size()) return one_away(b, a);
  if (b.size() - a.size() > 1 || a == b) return false;
  const std::size_t from = std::size_t(std::ranges::mismatch(a, b).in1 - a.begin());
  if (a.size() < b.size()) return a.substr(from) == b.substr(from + 1);
  if (a.substr(from + 1) == b.substr(from + 1)) return true;
  return from + 1 < a.size() && a[from] == b[from + 1] && a[from + 1] == b[from] && a.substr(from + 2) == b.substr(from + 2);
}

/// The command's or alias's word this one was likely meant as, or nothing.
std::string meant(const std::string& word, bool alone, bool addressed, const Aliases& aliases) {
  const std::string typed = small(word);
  if (addressed)
    for (const char* w : {"send", "ask"})
      if (one_away(typed, w)) return w; // whom it goes to is there already, so a short word will do
  std::vector<std::string> known;
  for (const Command& c : commands())
    if (c.word.find(' ') == std::string::npos) known.push_back(c.word);
  for (const char* w : own_words) known.emplace_back(w);
  for (const Aliases::Row& r : aliases.rows())
    if (!r.key && std::ranges::none_of(r.words.begin() + 1, r.words.end(), [](const std::string& w) { return w.front() != '{'; }))
      known.push_back(r.words.front());
  if (alone && typed != word && std::ranges::find(known, typed) != known.end()) return typed;
  for (const std::string& k : known) {
    if (!one_away(typed, k)) continue;
    // Short words are near many others: no, do; why, who. Only two letters that changed places count.
    std::string a = typed, b = k;
    std::ranges::sort(a), std::ranges::sort(b);
    if ((typed.size() >= 4 && k.size() >= 4) || a == b) return k;
  }
  return {};
}

/// Of a path, or of words that are to be one: without the quotes that somebody put around it, of whichever kind.
std::string bare(std::string path) {
  const auto off = [&](std::string_view quote) {
    if (path.starts_with(quote)) path.erase(0, quote.size());
    if (path.ends_with(quote)) path.erase(path.size() - quote.size());
  };
  for (const char* quote : {"\"", "'", "\xe2\x80\x9c", "\xe2\x80\x9d", "\xe2\x80\x9e", "\xe2\x80\x98", "\xe2\x80\x99"}) off(quote);
  return path;
}

/// What is meant by a word that other systems have for what is done with an application here. Without it, "uninstall
/// garden" is a letter to an agent. Nothing, when it is none of them; `why` says what it is.
std::string meant_of_application(const std::string& line, const std::vector<Word>& words, const Around& a, std::string* why) {
  static constexpr std::pair<const char*, const char*> others[] = {
      {"install", "get"}, {"add", "get"}, {"download", "get"}, {"fetch", "get"}, {"unzip", "take"}, {"upgrade", "get"}, {"update", "get"},
      {"uninstall", "drop"}, {"remove", "drop"}, {"delete", "drop"}, {"erase", "drop"}, {"start", "launch"}, {"show", "launch"},
      {"stop", "close"}, {"quit", "close"}, {"exit", "close"}, {"kill", "close"}, {"undo", "back"}, {"revert", "back"}, {"restore", "back"}, {"downgrade", "back"}, {"rollback", "back"}};
  const std::string all = bare(trimmed(line));
  if (small(all).ends_with(".zip") && (words.size() == 1 || all.find_first_of("\\/") < words.front().text.size()))
    return *why = "a .zip is put in by `take`", "take \"" + all + "\"";
  const std::string first = small(words.front().text);
  if (words.size() == 1 && (first == "list" || first == "app" || first == "applications" || first == "programs")) return *why = "`apps` lists the applications", "apps";
  const auto other = std::ranges::find_if(others, [&](const auto& each) { return first == each.first; });
  if (other == std::end(others) || words.size() < 2) return {};
  const std::string ours = other->second, rest = bare(trimmed(line.substr(words[1].begin)));
  if ((ours == "take" || ours == "get") && small(rest).ends_with(".zip")) return *why = "a .zip is put in by `take`", "take \"" + rest + "\"";
  if (words.size() != 2) return {};
  const std::string& what = words[1].text;
  if (ours == "get" && small(what).find("github.com/") != std::string::npos) return *why = "an application is fetched by `get`", "get " + what;
  const bool here = a.installed && a.installed(what);
  // `add` lets somebody into the session, and whoever is called as an application is may be meant.
  if (ours == "get" && first != "add" && (here || (a.offered && a.offered(what)))) return *why = here ? "a newer '" + what + "' is fetched by `get`" : "an application is fetched by `get`", "get " + what;
  if (first == "add" || !here) return {};
  return *why = "'" + words[1].text + "' is an application, and the word for that is `" + ours + "`", ours + " " + words[1].text;
}

/// What the session knows by this name, or why nothing can be made of it: `r` is then Waiting or Wrong.
std::shared_ptr<const loom::Schema> shape_for(Resolved& r, const Around& a, const std::string& name, std::uint32_t version) {
  if (!a.standing.connected) {
    r = wrong(std::move(r), a.standing.words.empty() ? "no session is up here" : a.standing.words);
    return nullptr;
  }
  auto s = a.shape ? a.shape(name, version) : nullptr;
  if (s) return s;
  if (a.no_such_shape && a.no_such_shape(name, version)) r = wrong(std::move(r), "the session knows no shape " + name);
  else r.kind = Kind::Waiting, r.wrong = "asking the session what " + name + " is";
  return nullptr;
}

Resolved prose(Resolved r, const std::string& words, const Around& a) {
  r.prose = true;
  if (trimmed(words).empty()) return wrong(std::move(r), "there are no words after the >");
  if (!a.prose_wrong.empty()) return wrong(std::move(r), a.prose_wrong, a.prose_right);
  // One word by itself was meant as a word of ours, and who wrote it wants to know which there are.
  if (a.prose_to.empty() && trimmed(words).find(' ') == std::string::npos) return wrong(std::move(r), "WeaverOS does not know this word. To see those it knows, type:", "help");
  if (a.prose_to.empty()) return wrong(std::move(r), "a sentence goes to an agent of yours, and none is chosen yet. Once one is let in, by `add <name>`, this chooses it:", "prose-to <name>");
  if (words.size() > most_text) return wrong(std::move(r), std::format("{} letters are too many for one letter; {} go", words.size(), most_text));
  if (zen::detail::whole_text(words) != words) return wrong(std::move(r), "some of it is no text, and would not arrive as it is");
  const auto shape = shape_for(r, a, "living.mail.Post", 1);
  if (!shape) return r;
  try {
    loom::Value v(shape);
    v.set("to", loom::Cell::text(a.prose_to)).set("about", loom::Cell::text("")).set("text", loom::Cell::text(words)).set("tag", loom::Cell::integer(0));
    r.message = std::move(v);
  } catch (const std::exception& e) {
    return wrong(std::move(r), std::string("this session's letters are of another kind: ") + e.what());
  }
  r.kind = Kind::Ask, r.to = {"living.mail"}, r.session = a.standing.session;
  r.command = command_named("post"), r.left = {"about", "tag"};
  return r;
}

/// The words after a command's, each put where the command wants it.
struct Filled {
  std::vector<std::pair<const Wants*, std::vector<std::string>>> given; ///< in the command's order; empty: left out
  std::string wrong;
};
Filled fill(const Command& c, const std::string& line, const std::vector<Word>& words, const Around& a) {
  Filled f;
  const std::size_t from = std::size_t(1 + std::ranges::count(c.word, ' ')); // `log find` is two words
  for (const Wants& w : c.wants) f.given.emplace_back(&w, std::vector<std::string>{});
  const auto put = [&](const Wants& w, std::string value) {
    if ((w.what == Wants::What::Path || (w.what == Wants::What::Place && value != "back")) && !value.empty() && value.find("://") == std::string::npos) // a link is no file, and whoever is asked says so
      value = zen::detail::utf8((a.folder / zen::detail::path_of(value)).lexically_normal());
    if (std::int64_t n = 0; w.what == Wants::What::Number) {
      const auto got = std::from_chars(value.data(), value.data() + value.size(), n);
      if (got.ec != std::errc{} || got.ptr != value.data() + value.size()) f.wrong = "'" + value + "' is no whole number, which " + w.field + " is";
    }
    if (w.field == "of" && value == "me") value = a.standing.name;
    std::ranges::find(f.given, &w, [](const auto& g) { return g.first; })->second.push_back(std::move(value));
  };
  const auto next = [&]() -> const Wants* {
    for (const auto& [w, given] : f.given)
      if (w->option.empty() && (given.empty() || w->what == Wants::What::Each)) return w;
    return nullptr;
  };
  for (std::size_t i = from; i < words.size() && f.wrong.empty(); ++i) {
    const Word& word = words[i];
    // `now` at the end of a line is a word of its own, as in `restart now`.
    const auto last = i + 1 == words.size() && (word.text == "now" || word.text == "back") ? std::ranges::find(c.wants, word.text, &Wants::option) : c.wants.end();
    if (!word.quoted && last != c.wants.end()) {
      put(*last, "true");
      continue;
    }
    if (!word.quoted && word.text.starts_with("--")) {
      const auto w = std::ranges::find(c.wants, word.text, &Wants::option);
      if (w == c.wants.end()) f.wrong = "'" + c.word + "' has no " + word.text;
      else if (w->what == Wants::What::Flag) put(*w, "true");
      else if (i + 1 == words.size()) f.wrong = word.text + " wants a " + w->field + " after it";
      else put(*w, words[++i].text);
      continue;
    }
    const Wants* w = next();
    if (!w) f.wrong = "'" + c.word + "' has no place for '" + word.text + "'";
    else if (w->what == Wants::What::Rest) {
      // As it was typed, but for quotes around the whole of it.
      put(*w, i + 1 == words.size() && word.quoted ? word.text : trimmed(line.substr(word.begin)));
      break;
    } else put(*w, word.text);
  }
  if (f.wrong.empty())
    for (const auto& [w, given] : f.given)
      if (w->must && given.empty() && f.wrong.empty()) f.wrong = "'" + c.word + "' wants a " + w->field;
  return f;
}

Resolved command(Resolved r, const Command& c, const std::string& line, const std::vector<Word>& words, const Around& a) {
  if (c.wants.size() == 1 && c.wants.front().what == Wants::What::Path && words.size() > 1) {
    // One path and nothing else, so all that is there is it.
    const std::string rest = trimmed(line.substr(words[1].begin)), path = bare(rest);
    if (words.size() > 2 || (path != words[1].text && !words[1].quoted)) return nearly(std::move(r), "a path with a space in it wants \" on both sides", c.word + " \"" + path + "\"");
  }
  Filled f = fill(c, line, words, a);
  if (!f.wrong.empty()) return wrong(std::move(r), f.wrong, usage(c));
  r.command = &c, r.seconds = c.seconds;
  r.installed = a.installed && words.size() > 1 && a.installed(words[1].text);
  if (c.shape.empty()) {
    r.kind = Kind::Local;
    for (auto& [w, given] : f.given) r.given.push_back(given.empty() ? w->given : given.front());
    return r;
  }
  const auto shape = shape_for(r, a, c.shape, c.version);
  if (!shape) return r;
  try {
    loom::Value v(shape);
    for (const auto& [name, is] : c.fixed) {
      const loom::Field* field = shape->find(name);
      if (field) v.set(name, field->type.kind == loom::Kind::Int ? loom::Cell::integer(std::strtoll(is.c_str(), nullptr, 10)) : field->type.kind == loom::Kind::Bool ? loom::Cell::boolean(is == "true") : loom::Cell::text(is));
    }
    for (auto& [w, given] : f.given) {
      const loom::Field* field = shape->find(w->field);
      if (!field) return wrong(std::move(r), "this session's " + c.shape + " has no " + w->field + ": it is of another version than the terminal");
      if (given.empty()) r.left.push_back(w->field);
      const std::string one = given.empty() ? w->given : given.front();
      if (field->type.kind == loom::Kind::List) {
        loom::Cell::Array all;
        for (std::string& each : given) all.push_back(loom::Cell::text(std::move(each)));
        v.set(w->field, loom::Cell::list(std::move(all)));
      } else if (field->type.kind == loom::Kind::Bool) v.set(w->field, loom::Cell::boolean(one == "true"));
      else if (field->type.kind == loom::Kind::Int) v.set(w->field, loom::Cell::integer(std::strtoll(one.c_str(), nullptr, 10)));
      else v.set(w->field, loom::Cell::text(one));
    }
    for (const loom::Field& field : shape->fields())
      if (field.required && !v.has(field.name))
        return wrong(std::move(r), "this session's " + c.shape + " wants a " + field.name + " too: it is of another version than the terminal");
    r.message = std::move(v);
  } catch (const std::exception& e) {
    return wrong(std::move(r), e.what(), usage(c));
  }
  r.kind = Kind::Ask, r.to = {c.role}, r.session = a.standing.session;
  return r;
}

/// `send @role Shape field=value ...`, in Loom's own grammar.
Resolved spoken(Resolved r, const std::string& line, bool waits, const Around& a) {
  const std::string verb = waits ? "ask" : "send", form = verb + " @<role> <Shape> field=value ...";
  const std::vector<loom::Token> tokens = loom::tokenize(line);
  if (tokens.size() < 2) return wrong(std::move(r), "'" + verb + "' wants to know whom: @a.role, #a-weave's-number, or * for all", form);
  loom::Address address = loom::Address::to_all();
  if (!loom::parse_address(tokens[1].text, address))
    return wrong(std::move(r), "'" + tokens[1].text + "' is nobody: @a.role, #a-weave's-number, or * for all", form);
  if (tokens[1].text == "*") r.to = {.all = true};
  else if (tokens[1].text[0] == '@') r.to = {tokens[1].text.substr(1)};
  else r.to = {.weave = std::strtoull(tokens[1].text.c_str() + 1, nullptr, 10)};
  if (waits && r.to.all) return wrong(std::move(r), "all are told, and nobody answers for all: send it, or ask one", "send" + line.substr(line.find("ask") + 3));
  if (tokens.size() < 3) return wrong(std::move(r), "'" + verb + "' wants a shape after whom", form);
  const std::string name = tokens[2].text;
  std::size_t from = 3;
  std::uint32_t version = 0;
  if (tokens.size() > 3 && !tokens[3].quoted && tokens[3].text.size() > 1 && tokens[3].text[0] == 'v' &&
      std::ranges::all_of(tokens[3].text.substr(1), [](char c) { return c >= '0' && c <= '9'; }))
    version = std::uint32_t(std::strtoul(tokens[3].text.c_str() + 1, nullptr, 10)), ++from;
  if (!shape_for(r, a, name, version)) return r;

  struct Source final : loom::ComposeSource {
    const Around& a;
    explicit Source(const Around& around) : a(around) {}
    std::shared_ptr<const loom::Schema> resolve_schema(std::string_view n, std::uint32_t v) const override { return a.shape(std::string(n), v); }
    std::optional<loom::Cell> resolve_ref(const loom::Ref& ref, std::string* error) const override {
      const loom::Value* v = a.answer ? a.answer(ref.label) : nullptr;
      const loom::Cell* c = v ? v->get(ref.field) : nullptr;
      if (!c && error) *error = v ? "$" + ref.label + " has no " + ref.field : "there is no answer $" + ref.label + " here";
      return c ? std::optional(*c) : std::nullopt;
    }
  } source(a);
  std::vector<loom::Arg> args;
  for (std::size_t i = from; i < tokens.size(); ++i) args.push_back(loom::lex_arg(tokens[i]));
  const loom::Composition made = loom::compose_message(source, name, version, args);
  if (made.status == loom::Composition::Status::Error) return wrong(std::move(r), made.error);
  if (made.status == loom::Composition::Status::NeedsInput) {
    std::string wants, right = line;
    for (const loom::FieldDesc& f : made.open_fields) {
      wants += (wants.empty() ? "" : ", ") + f.name + " (" + f.type + ")";
      right += " " + f.name + "=";
    }
    std::string why = name + " still wants " + wants;
    for (const std::string& u : made.unplaced) why += "; " + u + " fits more than one of its fields: say field=value";
    return wrong(std::move(r), why, right);
  }
  try {
    r.message = loom::assemble(made);
  } catch (const std::exception& e) {
    return wrong(std::move(r), e.what());
  }
  for (const loom::Field& f : made.schema->fields())
    if (!r.message->has(f.name)) r.left.push_back(f.name);
  r.kind = waits ? Kind::Ask : Kind::Send, r.session = a.standing.session;
  return r;
}

std::string said_to(const To& to) { return to.all ? "*" : !to.role.empty() ? "@" + to.role : "#" + std::to_string(to.weave); }

} // namespace

// ---- words ----

std::vector<Word> words_of(const std::string& line, bool* open) {
  std::vector<Word> out;
  Word now;
  bool started = false, in_quote = false;
  for (std::size_t i = 0; i < line.size(); ++i) {
    if (!in_quote && space(line[i])) {
      if (started) now.end = i, out.push_back(std::exchange(now, {})), started = false;
      continue;
    }
    if (!started) started = true, now.begin = i;
    if (line[i] == '"') in_quote = !in_quote, now.quoted = true;
    else now.text += line[i];
  }
  if (started) now.end = line.size(), out.push_back(std::move(now));
  if (open) *open = in_quote;
  return out;
}

std::string trimmed(const std::string& s) {
  const auto from = std::ranges::find_if_not(s, space);
  const auto to = std::find_if_not(s.rbegin(), std::make_reverse_iterator(from), space).base();
  return {from, to};
}

std::string small(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
  return s;
}

std::string harmless(const std::string& s, bool lines) {
  std::string out;
  for (std::size_t i = 0; i < s.size(); ++i) {
    const auto c = std::uint8_t(s[i]);
    const auto next = [&](std::size_t n) { return i + n < s.size() ? std::uint8_t(s[i + n]) : std::uint8_t(0); };
    if (c == '\n') out += lines ? "\n" : "\xe2\x8f\x8e "; // the sign of the key
    else if (c == '\t') out += "    ";
    else if (c < 0x20) out += "\xe2\x90", out += char(0x80 + c); // U+2400 and on: a picture of each
    else if (c == 0x7f) out += "\xe2\x90\xa1";
    else if (c == 0xc2 && next(1) >= 0x80 && next(1) < 0xa0) out += std::format("<{:02X}>", next(1)), ++i; // the same, once more
    else if (c == 0xe2 && ((next(1) == 0x80 && ((next(2) >= 0xaa && next(2) <= 0xae) || (next(2) >= 0x8b && next(2) <= 0x8f) || next(2) == 0xa8 || next(2) == 0xa9)) ||
                           (next(1) == 0x81 && next(2) >= 0xa0 && next(2) <= 0xaf)))
      out += std::format("<{:X}>", 0x2000 + (next(1) - 0x80) * 64 + (next(2) - 0x80)), i += 2; // turned around, or not seen at all
    else out += char(c);
  }
  return out;
}

bool good_name(const std::string& s) {
  return !s.empty() && s.size() <= 64 && small(s) != "all" && std::ranges::all_of(s, [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_'; });
}

std::string usual(const std::string& line) {
  static const std::pair<const char*, const char*> same[] = {{"exit", "quit"}, {"close", "quit"}, {"exit now", "quit now"}, {"close now", "quit now"}, {"cls", "clear"}, {"?", "help"}};
  for (const auto& [other, ours] : same)
    if (small(trimmed(line)) == other) return ours;
  return line;
}

bool is_reserved(const std::string& word) {
  return command_named(word) || std::ranges::find(own_words, word, [](const char* w) { return std::string(w); }) != std::end(own_words);
}

std::string with_folders_of(std::string path, const std::vector<std::string>& others) {
  const auto each_of = [](const std::string& all, auto&& what) {
    for (std::size_t at = 0; at <= all.size();) {
      const std::size_t end = std::min(all.find(';', at), all.size());
      std::string folder = all.substr(at, end - at);
      while (folder.size() > 3 && (folder.back() == '\\' || folder.back() == '/')) folder.pop_back();
      if (!folder.empty()) what(folder);
      at = end + 1;
    }
  };
  std::vector<std::string> there;
  std::string fresh;
  each_of(path, [&](const std::string& folder) { there.push_back(small(folder)); });
  for (const std::string& other : others)
    each_of(other, [&](const std::string& folder) {
      if (std::ranges::find(there, small(folder)) != there.end()) return;
      there.push_back(small(folder)), fresh += folder + ";";
    });
  if (fresh.empty()) return path;
  if (const std::size_t store = small(path).find("\\microsoft\\windowsapps"); store != std::string::npos) {
    const std::size_t begins = path.rfind(';', store);
    return path.insert(begins == std::string::npos ? 0 : begins + 1, fresh);
  }
  fresh.pop_back();
  return path + (path.empty() || path.ends_with(';') ? "" : ";") + fresh;
}

bool opens_in_a_tab(const std::string& word) { return word == "logs" || word == "push" || word == "commit" || word == "commits" || word == "pulls" || word == "needs"; }

// ---- a line ----

/// `open garden`, where garden is an application and no program is called so: the text that it is made of, to be changed while it runs.
/// Whoever types that may only want its window, so where there is no text it says which word opens that.
Resolved opened(Resolved r, const std::vector<Word>& words, const Around& a) {
  const std::string& name = words[1].text;
  const std::string what = words.size() > 2 ? words[2].text : "";
  const bool text = a.is_a_text && a.is_a_text(name);
  if (!what.empty() && what != "keep" && what != "back") return wrong(std::move(r), "after the name comes nothing more, or `keep`, or `back`", "open " + name);
  if (!what.empty() && !text) return nearly(std::move(r), "'" + name + "' is made of no text, so there is none to " + (what == "keep" ? "keep" : "go back to"), what == "back" ? "back " + name : "open " + name);
  if (what == "keep") return command(std::move(r), keep_line(), "open " + name, words_of("open " + name), a);
  if (!a.standing.connected) return wrong(std::move(r), a.standing.words.empty() ? "no session is up here, and it has the applications" : a.standing.words);
  r.kind = Kind::Local, r.command = command_named("open"), r.given = {name, what};
  if (what == "back") r.does = "gives " + name + " the text back that it had when you opened it", r.note = "what it has counted stays";
  else if (text) r.does = "opens the text that " + name + " is made of, " + (a.table ? "on your table" : "in your editor") + ", while it runs", r.note = "what you change there counts at once; `open " + name + " back` has it as it was";
  else r.does = "says where " + name + " comes from: it is made of no text that could be opened", r.note = "`launch " + name + "` opens its window";
  return r;
}

Resolved resolve(const std::string& typed, const Around& a) {
  static const Aliases none;
  const Aliases& aliases = a.aliases ? *a.aliases : none;
  Resolved r;
  r.typed = typed;
  std::string line = typed;
  std::vector<const Aliases::Row*> through;
  while (true) {
    const std::size_t first = std::size_t(std::ranges::find_if_not(line, space) - line.begin());
    if (first == line.size()) return through.empty() ? r : wrong(std::move(r), "'" + r.through.back() + "' comes down to nothing");
    if (line[first] == '>') {
      const std::size_t from = first + 1;
      return prose(std::move(r), line.substr(from + (from < line.size() && line[from] == ' ')), a);
    }
    const auto fit = aliases.fit(line);
    if (!fit) {
      if (const std::string word = usual(line); word != line) r.through.push_back(trimmed(line)), line = word;
      break;
    }
    r.through.push_back(fit->row->phrase);
    if (!fit->others.empty()) {
      std::string both = "'" + fit->row->phrase + "' is an alias of " + fit->row->from;
      for (const Aliases::Row* other : fit->others) both += " and of " + other->from;
      return wrong(std::move(r), both + ": one of them has to go");
    }
    if (!fit->wrong.empty()) return wrong(std::move(r), fit->wrong);
    if (std::ranges::find(through, fit->row) != through.end() || through.size() == most_aliases) {
      std::string round;
      for (const std::string& each : r.through) round += (round.empty() ? "" : ", then ") + each;
      return wrong(std::move(r), "these aliases go round and end in nothing: " + round);
    }
    through.push_back(fit->row);
    line = fit->line;
  }

  bool open = false;
  const std::vector<Word> words = words_of(line, &open);
  const std::string first = words.front().quoted ? "" : words.front().text;
  const std::string behind = first == "show" ? line.substr(words.front().end) : "";
  const bool said = (first == "close" && words.size() > 2) // "close the door, please", and "push the branch when it is done"
                    || ((first == "alerts" || first == "alert") && words.size() > 1 && !words[1].text.starts_with("-")) // "alerts would be nice, too", and "alert me when it is done"
                    || (first == "trust" && words.size() > 2 && !(words.size() == 3 && words[2].text == "back")) // "trust me, it works"
                    || (first == "show" && to_show(behind).what == ToShow::What::Nothing) // "show me what you did"
                    || (first != "logs" && first != "needs" && opens_in_a_tab(first) && words.size() > 1 && !words[1].text.starts_with("-"));
  if (std::string why, right = through.empty() ? meant_of_application(line, words, a, &why) : ""; !right.empty())
    return right.ends_with("<path>") ? wrong(std::move(r), std::move(why), std::move(right)) : nearly(std::move(r), std::move(why), std::move(right));
  if (is_reserved(first) && !said) {
    if (trimmed(line).find('\n') != std::string::npos) return wrong(std::move(r), "a command is one line, and this is more", as_prose(typed));
    const bool own = opens_in_a_tab(first);
    if (first == "run" || first == "open" || own) {
      if (words.size() < 2 && !own) return wrong(std::move(r), "'" + first + "' wants a program", first + " <program> ...");
      r.own_window = first == "open", r.given = {trimmed(line.substr(own ? 0 : words[1].begin))};
      if (const Found found = a.find ? a.find(r.given.front()) : Found{zen::detail::path_of(r.given.front()).native(), {}, {}}; found.line.empty())
        return first == "open" && words.size() <= 3 && !words[1].quoted && a.installed && a.installed(words[1].text) ? opened(std::move(r), words, a) : !own && words.size() == 2 && a.installed && a.installed(words[1].text) ? wrong(std::move(r), "'" + words[1].text + "' is an application, and `" + first + "` is for text programs", "launch " + words[1].text) : wrong(std::move(r), found.wrong, found.right);
      else r.start = found.line;
      r.kind = Kind::Program;
      return r;
    }
    if (first == "alias") { // what is in it is looked at there: a quote may well be open in a sentence
      AliasPlan plan = alias_of(line.substr(words.front().end), a);
      if (!plan.can()) return plan.near ? nearly(std::move(r), std::move(plan.wrong), std::move(plan.right)) : wrong(std::move(r), std::move(plan.wrong), std::move(plan.right));
      static constexpr const char* whats[] = {"list", "show", "put", "drop"};
      r.kind = Kind::Local, r.command = command_named(plan.wish.what == AliasWish::What::Drop ? "alias drop" : "alias");
      r.given = {whats[int(plan.wish.what)], plan.wish.name, plan.wish.line, plan.has};
      r.does = std::move(plan.does), r.note = std::move(plan.then);
      return r;
    }
    if (first == "shell") { // what is in it is the shell's to read, quotes and all
      const std::string rest = trimmed(line.substr(words.front().end));
      r.kind = Kind::Local, r.command = command_named("shell"), r.given = {rest};
      r.does = rest.empty() ? std::string("opens a shell in a tab") : std::string("types it in ") + (as_on_linux ? "your shell" : "PowerShell") + ", in a tab, and does not enter it";
      r.note = rest.empty() ? "" : "Enter there runs it, as you";
      return r;
    }
    if (open) return wrong(std::move(r), "a quote is opened and not closed", line + "\"");
    if (first == "show") {
      const ToShow it = to_show(behind);
      if (!it.wrong.empty()) return it.near ? nearly(std::move(r), it.wrong, it.right) : wrong(std::move(r), it.wrong, it.right);
      if (it.what != ToShow::What::All && !a.standing.connected) return wrong(std::move(r), a.standing.words.empty() ? "no session is up here, and it has the letters" : a.standing.words);
      return r.kind = Kind::Local, r.command = command_named("show"), r.given = {trimmed(behind)}, r.does = said_of(it), r;
    }
    if (first == "desk" && words.size() == 1) {
      if (a.desk_runs) return r.kind = Kind::Program, r.desk = true, r.given = {"desk"}, r;
      const Found found = a.desk ? a.desk() : Found{{}, "there is no desk here", {}};
      if (found.line.empty()) return wrong(std::move(r), found.wrong, found.right);
      r.kind = Kind::Program, r.desk = true, r.given = {"desk"}, r.start = found.line, r.beware = a.desk_beware, r.note = a.desk_note;
      return r;
    }
    if (first == "send" || first == "ask") return spoken(std::move(r), line, first == "ask", a);
    if (first == "live") {
      const std::string whole = trimmed(line);
      if (words.size() == 1) return command(std::move(r), live_line(LiveLine::All), whole, words_of(whole), a);
      if (words.size() == 2) return r.kind = Kind::Local, r.command = command_named("live"), r.given = {words[1].text}, r.does = "shows what " + words[1].text + " keeps, as it is now, in a place beside your line", r;
      const bool back = !words[2].quoted && words[2].text == "back", keep = !words[2].quoted && words[2].text == "keep";
      if (back || keep) { // a change by one of these names, with its number or `--all` after it
        const std::string without = trimmed(line.substr(0, words[2].begin)) + line.substr(words[2].end) + (keep ? " --keep" : "");
        return command(std::move(r), live_line(LiveLine::End), without, words_of(without), a);
      }
      const bool give = !words[2].quoted && words[2].text == "give", lay = !words[2].quoted && words[2].text == "lay";
      if (give || lay) { // `live garden give spring`, `live garden lay spring.txt`
        const std::string without = trimmed(line.substr(0, words[2].begin)) + line.substr(words[2].end);
        return command(std::move(r), live_line(give ? LiveLine::Give : LiveLine::Lay), without, words_of(without), a);
      }
      if (words.size() == 3) return wrong(std::move(r), "what is " + words[2].text + " to be? `live " + words[1].text + "` shows what it is", whole + " <value>");
      return command(std::move(r), live_line(LiveLine::Change), whole, words_of(whole), a);
    }
    const std::string both = words.size() > 1 && !words[1].quoted ? first + " " + words[1].text : "";
    const Command* c = command_named(both);
    if (first == "load" && words.size() > 2 && small(words[2].text).ends_with(".zip")) return wrong(std::move(r), "`load` wants the piece's library; a .zip is put in by `take`", "take \"" + words[2].text + "\"");
    if (first == "root" && !root_is_there) return wrong(std::move(r), "there is no root on Linux yet: what wants to run asks you in the session's dialog, and so does `lift`", "approvals");
    if (first == "root" && !r.through.empty()) return wrong(std::move(r), "root is opened by its own word, and never by an alias", "root");
    return command(std::move(r), c ? *c : *command_named(first), trimmed(line), words_of(trimmed(line)), a);
  }
  if (through.empty() && small(first) == "unalias" && words.size() > 1) return nearly(std::move(r), "an alias is taken out by `alias drop`", "alias drop " + trimmed(line.substr(words[1].begin)));
  if (!r.through.empty()) return wrong(std::move(r), "'" + r.through.back() + "' comes down to '" + line + "', which is no command", {});
  // Neither is it a letter. Nothing runs by this either: it stands in a shell then, and the last Enter is there.
  if (!said && is_for_a_shell(line, a.program)) {
    r.kind = Kind::Local, r.command = command_named("shell"), r.given = {trimmed(line)}, r.guessed = true;
    r.does = "that is for a shell, as `shell " + trimmed(line) + "`: types it in " + (as_on_linux ? "your shell" : "PowerShell") + ", in a tab, and does not enter it";
    r.note = "with > before it, it is a letter";
    return r;
  }
  // A sentence begins with a large letter, and a command never does.
  const bool sentence = words.size() > 1 && !first.empty() && first[0] >= 'A' && first[0] <= 'Z';
  if (!first.empty() && !sentence && !said && !is_of_every_day(first)) {
    if (const std::string word = meant(first, words.size() == 1, words.size() > 1 && words[1].text.starts_with('@'), aliases); !word.empty()) {
      return nearly(std::move(r), "'" + first + "' is no command, and nearly one", word + line.substr(words.front().end));
    }
  }
  // A word that came with a newer one is none in this window, and would go out as a letter: so did `restart` once.
  if (a.older && words.size() == 1 && first.size() > 2 && std::ranges::all_of(first, [](char c) { return (c >= 'a' && c <= 'z') || c == '-'; }) && !is_said_alone(first))
    return nearly(std::move(r), "'" + first + "' is no word in this window, which is older than WeaverOS is by now; the newer one may know it", "restart");
  return prose(std::move(r), typed, a);
}

Around any_day(const Around& a) {
  Around out;
  out.aliases = a.aliases, out.folder = a.folder, out.key = a.key;
  out.standing = {true, a.standing.name.empty() ? "you" : a.standing.name, "", 1};
  out.prose_to = "somebody";
  out.find = [](const std::string& command) { return Found{zen::detail::path_of(command).native(), {}, {}}; };
  out.desk = [] { return Found{zen::detail::path_of("desk").native(), {}, {}}; };
  return out;
}

bool same(const Resolved& a, const Resolved& b) {
  return a.kind == b.kind && a.typed == b.typed && a.to == b.to && a.session == b.session && a.given == b.given && a.command == b.command &&
         a.own_window == b.own_window && a.start == b.start && a.desk == b.desk && a.beware == b.beware && a.prose == b.prose && a.message.has_value() == b.message.has_value() &&
         (!a.message || loom::serialize(*a.message) == loom::serialize(*b.message));
}

Row row_of(const Resolved& r) {
  switch (r.kind) {
  case Kind::Nothing: return {};
  case Kind::Waiting: return {"", r.wrong};
  case Kind::Near:
  case Kind::Wrong: return {r.wrong, r.right};
  case Kind::Program:
    if (r.desk && r.start.empty()) return {"goes to the desk, which is open in a tab", ""};
    if (r.desk) return {(r.beware.empty() ? "opens" : r.beware + ". It opens") + " the desk in a tab: " + shown(r.start), r.note};
    return {(r.own_window ? "opens in a window of its own: " : "runs in a tab: ") + shown(r.start), ""};
  case Kind::Local: {
    if (!r.does.empty()) return {r.does, r.note};
    std::string does = r.command->word;
    for (const std::string& g : r.given)
      if (!g.empty()) does += " " + g;
    return {does, r.command->help};
  }
  default: return r.command ? plainly(r) : as_spoken(r);
  }
}

Row as_spoken(const Resolved& r) {
  if (!r.message) return row_of(r);
  const loom::Value& v = *r.message;
  Row out{(r.kind == Kind::Ask && !r.prose ? "ask " : "send ") + said_to(r.to) + " " + v.schema().name(), ""};
  if (v.schema().version() != 1) out.does += std::format(" v{}", v.schema().version());
  std::string last;
  for (std::size_t i = 0; i < v.field_count(); ++i) {
    const std::string& name = v.schema().fields()[i].name;
    if (std::ranges::find(r.left, name) != r.left.end()) {
      out.faint += (out.faint.empty() ? "not given: " : ", ") + name;
      if (const loom::Cell* c = v.at(i); c && as_typed(*c) != "\"\"") out.faint += " (" + as_typed(*c) + ")";
    } else if (r.prose && name == "text") last = " text=" + v.at(i)->as_text(); // as it was typed, and last
    else if (const loom::Cell* c = v.at(i)) out.does += " " + name + "=" + as_typed(*c);
  }
  out.does += last;
  return out;
}

std::string as_prose(const std::string& typed) { return "> " + typed; }

// ---- completion ----

std::vector<std::string> completions(const std::string& typed, const Aliases& aliases, const There& there) {
  const std::vector<Word> words = words_of(typed);
  const bool fresh = typed.empty() || space(typed.back());
  const std::size_t at = words.size() - (fresh ? 0 : 1); // the word that is being typed
  const std::string begun = fresh ? "" : words.back().text;
  std::vector<std::string> may;
  const auto add = [&](const std::vector<std::string>& more) { may.insert(may.end(), more.begin(), more.end()); };
  if (typed.find_first_not_of(" \t") != std::string::npos && trimmed(typed)[0] == '>') return {};
  if (const std::size_t eq = typed.find(" = "); at > 0 && words[0].text == "alias" && eq != std::string::npos) return completions(typed.substr(eq + 3), aliases, there); // the line it is to stand for
  if (at == 0) {
    for (const Command& c : commands())
      if (c.word.find(' ') == std::string::npos) may.push_back(c.word);
    for (const char* w : own_words) may.emplace_back(w);
    for (const Aliases::Row& r : aliases.rows())
      if (!r.key) may.push_back(r.phrase.substr(0, r.phrase.find(" {")));
  } else if (const std::string& first = words[0].text; first == "send" || first == "ask") {
    if (at == 1) for (const std::string& role : there.roles) may.push_back("@" + role);
    else if (at == 2) add(there.shapes);
    else if (const auto shape = there.shape ? there.shape(words[2].text, 0) : nullptr)
      for (const loom::Field& f : shape->fields())
        if (typed.find(" " + f.name + "=") == std::string::npos) may.push_back(f.name + "=");
  } else if (first == "open" && at == 2 && std::ranges::contains(there.names, words[1].text)) add({"keep", "back"});
  else if (const Command* one = command_named(first)) {
    const Command* two = at > 1 ? command_named(first + " " + words[1].text) : nullptr;
    const Command* c = two ? two : one;
    if (at == 1)
      for (const Command& each : commands())
        if (each.word.starts_with(first + " ")) may.push_back(each.word.substr(first.size() + 1));
    std::size_t place = 0;
    for (std::size_t i = two ? 2 : 1; i < at; ++i) place += !words[i].text.starts_with("--");
    std::vector<const Wants*> by_place;
    for (const Wants& w : c->wants)
      if (w.option.empty()) by_place.push_back(&w);
    if (begun.starts_with("--")) {
      for (const Wants& w : c->wants)
        if (!w.option.empty() && w.option != "--tag") may.push_back(w.option);
    } else if (place < by_place.size()) {
      const Wants& w = *by_place[place];
      if ((w.what == Wants::What::Path || w.what == Wants::What::Place) && there.files) add(there.files(begun));
      else if (w.field == "name" || w.field == "piece" || w.field == "to") {
        if (c->word == "get" || c->word == "apps") add(there.offers);
        add(there.names);
      }
      else if (w.field == "alias" || c->word == "alias") {
        for (const Aliases::Row& r : aliases.rows()) may.push_back((r.key ? "key " : "") + r.phrase);
      }
      else if (w.field == "path" && c->word == "live") add({"back", "keep", "give", "lay"});
      else if (c->word == "open" && at == 1) add(there.names);
      else if (w.field == "role") add(there.roles);
      else if (w.field == "option")
        for (const living::Option& each : living::list::options) may.push_back(each.name);
      else if (w.field == "command")
        for (const Command& each : commands()) may.push_back(each.word);
    }
  }
  std::vector<std::string> out;
  for (std::string& m : may)
    if (m.size() > begun.size() && small(m).starts_with(small(begun)) && std::ranges::find(out, m) == out.end()) out.push_back(std::move(m));
  std::ranges::stable_sort(out, {}, [](const std::string& s) { return s.size(); });
  return out;
}

} // namespace terminal
