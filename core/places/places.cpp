#include "places.hpp"

#include <folder.hpp>
#include <small.hpp>

#include <zen/content_id.hpp>
#include <zengine/kept.hpp>

#include <algorithm>
#include <format>
#include <fstream>
#include <utility>

namespace living::places {

using fetch::Answer;
using fetch::Went;
using apps::line_of;
using zen::Kept;

namespace {

constexpr const char* github = "github.com";
constexpr std::size_t most_rows = 500;

std::string small(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = char(c + 32);
  return s;
}
std::string text_at(const Kept& row, const char* name) {
  const Kept* v = row.find(name);
  return v && v->as_text() ? *v->as_text() : std::string{};
}
bool only(const std::string& s, std::size_t most, const char* more) {
  return !s.empty() && s.size() <= most && std::ranges::all_of(s, [&](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || std::string_view(more).contains(c); });
}
bool good_name(const std::string& n) {
  return only(n, 64, "-_") && std::ranges::none_of(std::initializer_list<const char*>{"core", "seed", "all", "root"}, [&](const char* each) { return same_name(n, each); });
}
bool good_repo(const std::string& r) {
  const std::size_t slash = r.find('/');
  if (slash == std::string::npos) return false;
  const std::string owner = r.substr(0, slash), name = r.substr(slash + 1);
  return only(owner, 39, "-") && only(name, 100, "-_.") && name != "." && name != "..";
}

} // namespace

// ---- a list ----

const Place* List::named(const std::string& name) const {
  const auto at = std::ranges::find_if(all, [&](const Place& p) { return same_name(p.name, name); });
  return at == all.end() ? nullptr : &*at;
}

std::string repo_of(const std::string& address, std::string* why) {
  const std::string whole = address.find("://") == std::string::npos ? "https://" + address : address;
  const fetch::Address a = fetch::parts_of(whole);
  if (a.host.empty()) return *why = "that is no address that can be asked", std::string{};
  if (a.host != github && a.host != "www.github.com") return *why = a.host + " is no place that WeaverOS knows how to ask: applications come from https://github.com/<who>/<what>, or from a .zip, by `take`", std::string{};
  if (a.kind != "https" || a.port != 443) return *why = "GitHub is asked over https alone: https://github.com/<who>/<what>", std::string{};
  std::string path = a.path.substr(1, a.path.find('?') == std::string::npos ? std::string::npos : a.path.find('?') - 1);
  const std::size_t slash = path.find('/');
  if (slash != std::string::npos) path.resize(std::min(path.find('/', slash + 1), path.size()));
  if (small(path).ends_with(".git")) path.resize(path.size() - 4);
  if (!good_repo(path)) return *why = "that names no repository: https://github.com/<who>/<what>", std::string{};
  return path;
}
std::string address_of(const std::string& repo) { return std::string("https://") + github + "/" + repo; }
std::string shown(const std::string& repo) { return std::string(github) + "/" + small(repo); }
bool same_repo(const std::string& a, const std::string& b) { return small(a) == small(b); }

List read(const std::string& text, bool own) {
  List out;
  const auto whole = Kept::from_text(text);
  const Kept* form = whole ? whole->find("form") : nullptr;
  const Kept* rows = whole ? whole->find("all") : nullptr;
  if (!form || !form->as_whole() || !rows || !rows->list()) return out.troubles.push_back("it cannot be read: it wants {\"form\": 1, \"all\": [{\"name\": ..., \"repo\": \"https://github.com/...\"}]}"), out;
  if (*form->as_whole() > 1) return out.troubles.push_back("it was written for a newer WeaverOS than this"), out;
  for (const Kept& row : *rows->list()) {
    if (out.all.size() == most_rows) {
      out.troubles.push_back(std::format("it has more than {} places, and the rest is passed over", most_rows));
      break;
    }
    Place p{.name = text_at(row, "name"), .title = line_of(text_at(row, "title"), 60), .is = line_of(text_at(row, "is"), 120), .kind = text_at(row, "kind"), .own = own};
    std::string why;
    p.repo = repo_of(text_at(row, "repo"), &why);
    if (!good_name(p.name)) why = "a name is letters, digits, - and _";
    else if (out.named(p.name)) why = "that name is in it twice";
    if (!why.empty()) {
      out.troubles.push_back("'" + line_of(p.name, 60) + "' is passed over: " + why);
      continue;
    }
    if (p.kind != "boxed" && p.kind != "native") p.kind.clear();
    const Kept* soon = row.find("soon");
    p.soon = soon && soon->as_bool().value_or(false);
    if (const Kept* account = own ? nullptr : row.find("account")) p.account = account->as_whole().value_or(0);
    if (p.title.empty()) p.title = p.name;
    out.all.push_back(std::move(p));
  }
  return out;
}

bool alike(const std::string& a, const std::string& b) {
  // What the eye goes by: signs that look alike are one, a doubled one is one, and what is only between or before is none.
  const auto seen = [](const std::string& name) {
    std::string out, all = small(name);
    if (all.starts_with("the-") || all.starts_with("the_")) all.erase(0, 4);
    for (std::size_t i = 0; i < all.size(); ++i) {
      char c = all[i];
      if (c == '-' || c == '_') continue;
      if (all.compare(i, 2, "rn") == 0) c = 'm', ++i;
      else if (all.compare(i, 2, "vv") == 0) c = 'w', ++i;
      else if (c == '0') c = 'o';
      else if (c == '1' || c == 'i') c = 'l';
      else if (c == '5') c = 's';
      if (out.empty() || out.back() != c) out += c;
    }
    return out;
  };
  return small(a) != small(b) && seen(a) == seen(b);
}

std::string text_of(const std::vector<Place>& all) {
  Kept::List rows;
  for (const Place& p : all) {
    Kept row(Kept::Map{});
    row["name"] = p.name, row["title"] = p.title, row["is"] = p.is, row["kind"] = p.kind, row["repo"] = address_of(p.repo);
    rows.push_back(std::move(row));
  }
  Kept whole(Kept::Map{});
  whole["form"] = 1, whole["all"] = Kept(std::move(rows));
  return whole.to_text();
}

// ---- a release ----

std::optional<Release> release_of(const std::string& text, std::string* why) {
  const auto no = [&](const char* words) { return *why = words, std::nullopt; };
  const auto all = Kept::from_text(text);
  if (!all || !all->map()) return no("what it says of itself (release.json) cannot be read");
  const Kept *form = all->find("form"), *bytes = all->find("bytes");
  if (!form || !form->as_whole()) return no("what it says of itself (release.json) cannot be read");
  if (*form->as_whole() > 1) return no("it was put together for a newer WeaverOS than this one");
  Release r{.name = text_at(*all, "name"), .title = line_of(text_at(*all, "title"), 60), .is = line_of(text_at(*all, "is"), 120), .version = text_at(*all, "version"), .kind = text_at(*all, "kind"),
            .weaveros = text_at(*all, "weaveros"), .file = text_at(*all, "file"), .sha256 = small(text_at(*all, "sha256")), .bytes = bytes ? std::uint64_t(std::max<std::int64_t>(0, bytes->as_whole().value_or(0))) : 0};
  if (r.title.empty()) r.title = r.name;
  if (!good_name(r.name)) return no("it does not say what it is called, or by a name that cannot be one here");
  if (!only(r.version, 40, ".-+_")) return no("it does not say which version it is");
  if (r.kind != "boxed" && r.kind != "native") return no("it does not say whether it is boxed");
  if (!only(r.file, 100, ".-_") || r.file.starts_with('.') || !small(r.file).ends_with(".zip")) return no("it names no .zip");
  if (r.sha256.size() != 64 || r.sha256.find_first_not_of("0123456789abcdef") != std::string::npos) return no("it does not say what its .zip has to add up to (sha256), so nobody could tell whether the right one came");
  if (r.bytes == 0) return no("it does not say how large its .zip is");
  if (r.bytes > most) return no("its .zip is larger than 1 GB, which is not taken");
  if (!r.weaveros.empty() && !only(r.weaveros, 40, ".-+_")) r.weaveros.clear();
  return r;
}

// ---- GitHub ----

struct GitHub::Got {
  Answer answer;
  std::string at;    ///< the last address of github.com itself that it went by
  std::string moved; ///< what stands for the repository now is this one
  std::string body;
};

/// Ask, and go where the answer sends one, as long as that is GitHub: a release lies on a machine of its own. Each time it is
/// looked at whether it is still the repository that was asked for: one that was renamed or given away sends one on.
GitHub::Got GitHub::follow(const std::string& repo, std::string address, fetch::Question q) const {
  Got got;
  if (!q.take) q.take = [&](std::string_view more) { return got.body += more, true; };
  for (int hop = 0; hop < 6; ++hop) {
    const fetch::Address now = fetch::parts_of(address);
    if (now.host == github) got.at = address;
    q.address = _stand_in.empty() ? address : _stand_in + "/" + now.host + now.path;
    q.on_this_pc = !_stand_in.empty();
    got.answer = fetch::ask(q);
    if (got.answer.went != Went::Well || got.answer.status < 300 || got.answer.status > 399) return got;
    const std::string to = got.answer.elsewhere.starts_with('/') && !got.answer.elsewhere.starts_with("//") ? "https://" + now.host + got.answer.elsewhere : got.answer.elsewhere;
    const fetch::Address next = fetch::parts_of(to);
    if (next.kind != "https" || next.port != 443 || (next.host != github && !next.host.ends_with(".githubusercontent.com"))) {
      got.answer.went = Went::Refused, got.answer.words = next.host.empty() ? "to an address that is none" : "to " + next.host;
      return got;
    }
    if (std::string ignored; next.host == github)
      if (const std::string is = repo_of(to, &ignored); !is.empty() && !same_repo(is, repo)) return got.moved = is, got;
    address = to;
  }
  return got.answer.went = Went::Refused, got.answer.words = "round and round", got;
}

namespace {
/// In words for a person, why nothing came. Empty when that is not it.
std::string trouble_of(const Answer& a) {
  switch (a.went) {
  case Went::Well: break;
  case Went::NoNetwork: return "GitHub could not be reached. Is this PC on the internet?";
  case Went::NotShown: return "What answered in GitHub's place could not show that it is GitHub, so nothing was taken from it. The network of a hotel or an office does that at times, before one has signed in there; and a wrong date on this PC does it too";
  case Went::Late: return "GitHub did not answer in time. Try it again in a minute";
  case Went::Half: return "The connection broke off before all of it had come. Try it again";
  case Went::TooMuch: return "What came is larger than it was said to be, so it was let go";
  case Went::LetGo: return "It was let go, as the session ended";
  case Went::Refused: return "GitHub sends one on " + a.words + ", which is not GitHub, so nothing was taken from there";
  case Went::NoMeans: return "This system has nothing to fetch with: it takes libcurl (on Ubuntu and Debian: sudo apt install libcurl4)";
  }
  if (a.status == 403 || a.status == 429) {
    const std::string when = a.again > 0 ? std::format("in {} minute{}", (a.again + 59) / 60, a.again > 60 ? "s" : "") : "in an hour";
    return "GitHub has had many questions from this network and answers no more for now, which it does to everybody who has no account there. Try it again " + when;
  }
  if (a.status >= 500) return std::format("GitHub has trouble of its own now (it says {}). Try it again in a few minutes", a.status);
  return {};
}
std::string moved_words(const std::string& repo, const std::string& to) {
  return shown(repo) + " is " + shown(to) + " now. That may be the same people under another name, or somebody else who has it now. If you know them, `get " + address_of(to) + "`";
}
} // namespace

std::optional<GitHub::Got> GitHub::in_newest(const std::string& repo, const char* file, const std::string& none, std::stop_token stop, std::string* why, std::string* moved) const {
  const auto no = [&](std::string words) { return *why = std::move(words), std::nullopt; };
  const auto elsewhere = [&](const std::string& to) { return moved ? void(*moved = to) : void(), no(moved_words(repo, to)); };
  Got got = follow(repo, address_of(repo) + "/releases/latest/download/" + file, {.most = 256 << 10, .stop = stop});
  if (!got.moved.empty()) return elsewhere(got.moved);
  if (const std::string trouble = trouble_of(got.answer); !trouble.empty()) return no(trouble);
  if (got.answer.status == 404) { // no repository, no release, or none of ours
    const Got page = follow(repo, address_of(repo) + "/releases/latest", {.only_whether = true, .stop = stop});
    if (!page.moved.empty()) return elsewhere(page.moved);
    if (const std::string trouble = trouble_of(page.answer); !trouble.empty()) return no(trouble);
    if (page.answer.status == 404)
      return no(shown(repo) + " is not to be had yet, or not for you: GitHub says the same of what is not there and of what is private");
    if (page.at.find("/releases/tag/") == std::string::npos) return no(shown(repo) + " is there, and has no release yet: there is only its source, which somebody who builds can use");
    return no("The newest release of " + shown(repo) + " has nothing in it that WeaverOS can put in: " + none);
  }
  if (got.answer.status != 200) return no(std::format("GitHub answered {} for {}, which says nothing that can be used", got.answer.status, shown(repo)));
  return got;
}

/// All else is fetched from this very release, though a newer one come meanwhile.
bool GitHub::of_that(Release& r, const std::string& repo, const std::string& at, std::string* why) const {
  const std::string marks = "/releases/download/";
  const std::size_t tag = at.find(marks), end = at.rfind('/');
  if (tag == std::string::npos || end <= tag + marks.size()) return *why = "GitHub does not say which release of " + shown(repo) + " is the newest", false;
  r.repo = repo, r.tag = line_of(at.substr(tag + marks.size(), end - tag - marks.size()), 60), r.files = at.substr(0, end + 1);
  return true;
}

std::optional<Whose> whose_in(const std::string& text, const std::string& repo) {
  const auto all = Kept::from_text(text);
  if (!all || !all->map() || !same_repo(text_at(*all, "full_name"), repo)) return {};
  const auto number = [](const Kept& of) {
    const Kept* id = of.find("id");
    return id ? id->as_whole().value_or(0) : 0;
  };
  const Kept* owner = all->find("owner");
  const Whose out{.account = owner && owner->map() ? number(*owner) : 0, .repository = number(*all)};
  return out.account > 0 && out.repository > 0 ? std::optional(out) : std::nullopt;
}

std::optional<Whose> GitHub::whose(const std::string& repo, std::stop_token stop, std::string* why) const {
  std::string body;
  fetch::Question q{.address = (_stand_in.empty() ? std::string("https:/") : _stand_in) + "/api.github.com/repos/" + repo, .most = 1 << 20, .take = [&](std::string_view more) { return body += more, true; }, .stop = stop, .on_this_pc = !_stand_in.empty()};
  const Answer a = fetch::ask(q);
  if (*why = trouble_of(a); !why->empty()) return std::nullopt;
  // One that sends elsewhere is not followed: whoever asks has just been at this address, and found something there.
  const auto out = a.status == 200 ? whose_in(body, repo) : std::nullopt;
  if (!out) *why = a.status == 200 ? "What GitHub answered says nothing that can be used" : std::format("GitHub answered {}, which says nothing that can be used", a.status);
  return out;
}

std::optional<Release> GitHub::newest(const std::string& repo, std::stop_token stop, std::string* why, std::string* moved) const {
  const auto no = [&](std::string words) { return *why = std::move(words), std::nullopt; };
  const auto found = in_newest(repo, "release.json", "no release.json says what there is", stop, why, moved);
  if (!found) return std::nullopt;
  const Got& got = *found;
  std::string bad;
  std::optional<Release> r = release_of(got.body, &bad);
  if (!r) return no("The newest release of " + shown(repo) + " cannot be used: " + bad);
  if (!of_that(*r, repo, got.at, why)) return std::nullopt;
  return r;
}

bool later(const std::string& a, const std::string& b) { return apps::newer(a, b) > 0; }

std::optional<Release> weaveros_in(const std::string& sums, const std::string& ends, std::string* why) {
  const std::string begins = "weaveros-";
  std::optional<Release> out;
  for (std::size_t at = 0; at < sums.size();) {
    const std::size_t end = std::min(sums.find('\n', at), sums.size());
    std::string row = sums.substr(at, end - at);
    at = end + 1;
    if (row.ends_with('\r')) row.pop_back();
    const std::size_t name = row.find_first_not_of(" *", 64);
    if (row.size() < 66 || row[64] != ' ' || name == std::string::npos) continue;
    const std::string file = row.substr(name), sum = small(row.substr(0, 64));
    if (!file.starts_with(begins) || !file.ends_with("-" + ends) || file.size() <= begins.size() + ends.size() + 1) continue;
    const std::string version = file.substr(begins.size(), file.size() - begins.size() - ends.size() - 1);
    // Nothing but a version stands between the two, so that `setup.exe` is not found in another kind of it.
    if (!std::ranges::all_of(version, [](char c) { return c == '.' || (c >= '0' && c <= '9'); }) || !std::ranges::all_of(sum, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); })) continue;
    if (out) return *why = "its SHA256SUMS names two files of that kind", std::nullopt;
    out = Release{.name = "weaveros", .title = "WeaverOS", .version = version, .file = file, .sha256 = sum};
  }
  if (!out) *why = "its SHA256SUMS names no file for this kind of WeaverOS (" + ends + ")";
  return out;
}

std::optional<Release> GitHub::newest_weaveros(const std::string& ends, const std::string& have, std::stop_token stop, std::string* why, std::string* unsaid, std::string* notes) const {
  std::string repo = weaveros_repo, moved;
  bool ours = false;
  const auto is_ours = [&] {
    const auto now = whose(repo, stop, unsaid);
    if (now && now->account != weaveros_account) return *why = shown(repo) + " is another account's now, and not the one's that WeaverOS is from. No newer WeaverOS is taken from there", false;
    return ours = now.has_value(), true;
  };
  auto got = in_newest(repo, "SHA256SUMS", "no SHA256SUMS says what there is", stop, why, &moved);
  if (!got && !moved.empty()) { // the account is called otherwise by now, or its page went to somebody else
    const std::string was = std::exchange(repo, moved);
    if (!is_ours()) return std::nullopt;
    if (!ours) return *why = shown(was) + " is " + shown(repo) + " now, and it could not be found out whose page that is. " + *unsaid, std::nullopt;
    got = in_newest(repo, "SHA256SUMS", "no SHA256SUMS says what there is", stop, why);
  }
  if (!got) return std::nullopt;
  std::string bad;
  std::optional<Release> r = weaveros_in(got->body, ends, &bad);
  if (!r) return *why = "The newest release of " + shown(repo) + " cannot be used: " + bad, std::nullopt;
  if (!of_that(*r, repo, got->at, why)) return std::nullopt;
  if (!later(r->version, have)) return r; // nobody takes that one
  if (!ours && !is_ours()) return std::nullopt;
  if (notes) {
    Got page = follow(repo, r->files + "CHANGELOG.md", {.most = 256 << 10, .stop = stop});
    *notes = page.moved.empty() && page.answer.went == Went::Well && page.answer.status == 200 ? std::move(page.body) : std::string{};
  }
  return r;
}

bool GitHub::fetch(const Release& r, const fs::path& to, std::stop_token stop, const std::function<void(std::uint64_t)>& heard, std::string* why) const {
  std::error_code none;
  const auto no = [&](std::string words) { return *why = std::move(words), fs::remove(to, none), false; };
  bool full = false;
  std::uint64_t came = 0;
  Got got;
  {
    std::ofstream out(to, std::ios::binary | std::ios::trunc);
    got = follow(r.repo, r.files + r.file, {.most = r.bytes ? r.bytes : most, .take = [&](std::string_view more) {
      out.write(more.data(), std::streamsize(more.size()));
      if (!out) return full = true, false;
      if (came += more.size(); heard) heard(came);
      return true;
    }, .stop = stop});
    full = full || !out.flush();
  }
  if (full) return no("It could not be written on this PC: is the disk full?");
  if (!got.moved.empty()) return no(moved_words(r.repo, got.moved));
  if (const std::string trouble = trouble_of(got.answer); !trouble.empty()) return no(trouble);
  if (got.answer.status != 200) return no(std::format("The release of {} names {}, and GitHub answers {} for it: its maker has to mend that", shown(r.repo), r.file, got.answer.status));
  if (r.bytes && came != r.bytes) return no(std::format("{} of {} bytes came. Try it again", came, r.bytes));
  // Loom names a file's bytes by the first half of their SHA-256, which is as much as nobody can meet on purpose, and is what everything
  // that is allowed here goes by.
  const std::string is = loom::file_content_id_or_empty(utf8(to));
  if (is.empty() || !r.sha256.starts_with(is)) return no("What came is not what the release of " + shown(r.repo) + " says it has: its sum (sha256) is another. It was thrown away. Try it once more, and tell its maker if it says so again");
  return true;
}

} // namespace living::places
