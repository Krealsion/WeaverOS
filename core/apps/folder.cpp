#include "folder.hpp"
#include "zip.hpp"

#include <held.hpp>
#include <small.hpp>

#include <zen/content_id.hpp>
#include <zengine/kept.hpp>
#include <zengine/words.hpp>

#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <format>
#include <map>
#include <set>
#include <thread>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace living::apps {

using zen::Kept;

namespace {

#if defined(_WIN32)
constexpr const char *native = ".dll", *native_elsewhere = ".so";
#else
constexpr const char *native = ".so", *native_elsewhere = ".dll";
#endif
constexpr std::uint64_t most_of_itself = 64 * 1024; ///< what a maker says of an application: its name, version and a line or two

/// On the disk before this returns, though the power go.
void settled(const fs::path& what) {
#if defined(_WIN32)
  if (const HANDLE h = ::CreateFileW(what.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); h != INVALID_HANDLE_VALUE)
    (void)::FlushFileBuffers(h), (void)::CloseHandle(h);
#else // of a folder too, which is where a rename is written down
  if (const int f = ::open(what.c_str(), O_RDONLY); f >= 0) (void)::fsync(f), (void)::close(f);
#endif
}

/// A file, a piece at a time as it is given. True when all of it was, and is on the disk.
bool write_to(const fs::path& file, const std::function<bool(const zip::Taker&)>& gives) {
  {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out || !gives([&](std::string_view more) { return bool(out.write(more.data(), std::streamsize(more.size()))); })) return false;
    out.flush();
    if (!out) return false;
  }
  settled(file);
  return true;
}

bool put_file(const fs::path& file, const std::string& bytes) {
  return write_to(file, [&](const zip::Taker& put) { return put(bytes); });
}

/// In one step. Tried for a second: a program that looks for viruses may hold what was just written.
bool moved(const fs::path& from, const fs::path& to, std::string* why) {
  std::error_code bad;
  for (int tries = 0; tries < 20; ++tries) {
    if (tries) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    fs::rename(from, to, bad);
    if (!bad) return settled(to.parent_path()), true;
  }
  return *why = utf8(to) + " could not be written: " + bad.message(), false;
}

std::string text_at(const Kept& row, const char* name) {
  const Kept* v = row.find(name);
  return v && v->as_text() ? *v->as_text() : std::string{};
}

bool good_version(const std::string& v) {
  return !v.empty() && v.size() <= 40 && std::ranges::all_of(v, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-' || c == '+' || c == '_'; });
}
bool good_name(const std::string& n) {
  return !n.empty() && n.size() <= 64 && std::ranges::all_of(n, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_'; });
}

Kept row_of(const Version& v) {
  Kept row(Kept::Map{});
  row["n"] = v.n, row["version"] = v.version, row["about"] = v.about, row["source"] = v.source, row["library"] = v.library, row["build"] = v.build, row["boxed"] = v.boxed;
  row["from"] = v.from, row["sum"] = v.sum, row["by"] = v.by, row["at"] = v.at;
  if (!v.repo.empty()) row["repo"] = v.repo, row["release"] = v.release;
  if (v.account) row["account"] = v.account, row["repository"] = v.repository;
  if (!v.unsaid.empty()) row["unsaid"] = v.unsaid;
  if (v.own) row["own"] = true;
  if (!v.other.empty()) row["other"] = v.other, row["other_build"] = v.other_build;
  return row;
}
Version version_at(const Kept& all, const char* name) {
  Version v;
  const Kept* row = all.find(name);
  const Kept *n = row ? row->find("n") : nullptr, *boxed = row ? row->find("boxed") : nullptr, *own = row ? row->find("own") : nullptr;
  if (!n) return v;
  v.n = int(n->as_whole().value_or(0)), v.boxed = boxed && boxed->as_bool().value_or(false), v.own = own && own->as_bool().value_or(false);
  v.version = text_at(*row, "version"), v.about = text_at(*row, "about"), v.source = text_at(*row, "source"), v.library = text_at(*row, "library"), v.build = text_at(*row, "build");
  v.from = text_at(*row, "from"), v.sum = text_at(*row, "sum"), v.by = text_at(*row, "by"), v.at = text_at(*row, "at"), v.repo = text_at(*row, "repo"), v.release = text_at(*row, "release");
  v.other = text_at(*row, "other"), v.other_build = text_at(*row, "other_build"), v.unsaid = text_at(*row, "unsaid");
  const auto number_at = [&](const char* key) {
    const Kept* k = row->find(key);
    return k ? std::max<std::int64_t>(0, k->as_whole().value_or(0)) : 0;
  };
  v.account = number_at("account"), v.repository = number_at("repository");
  return v;
}

std::string text_of(const App& app) {
  Kept all(Kept::Map{});
  all["name"] = app.name;
  for (const auto& [name, v] : {std::pair{"now", &app.now}, {"before", &app.before}, {"next", &app.next}})
    if (*v) all[name] = row_of(*v);
  if (app.as_it_was) all["as_it_was"] = true;
  if (app.as_it_was && !app.copy.empty()) all["copy"] = app.copy;
  if (!app.closed.empty()) all["closed"] = app.closed;
  if (!app.denied.empty()) all["denied"] = app.denied;
  return all.to_text();
}

std::optional<int> number(const std::string& s) {
  int n = 0;
  const auto got = std::from_chars(s.data(), s.data() + s.size(), n);
  return !s.empty() && got.ec == std::errc{} && got.ptr == s.data() + s.size() ? std::optional(n) : std::nullopt;
}

} // namespace

bool moved_whole(const fs::path& from, const fs::path& to, std::string* why) { return moved(from, to, why); }

bool write_lasting(const fs::path& file, const std::string& bytes, std::string* why) {
  fs::path beside = file;
  beside += ".new";
  if (!put_file(beside, bytes)) return *why = utf8(beside) + " could not be written", false;
  return moved(beside, file, why);
}

std::string line_of(const std::string& words, std::size_t most) {
  const std::string s = zen::detail::whole_text(words);
  std::string out;
  for (std::size_t i = 0; i < s.size(); ++i) {
    const auto at = [&](std::size_t n) { return i + n < s.size() ? std::uint8_t(s[i + n]) : std::uint8_t(0); };
    if (at(0) == 0xE2 && ((at(1) == 0x80 && ((at(2) >= 0x8B && at(2) <= 0x8F) || (at(2) >= 0xA8 && at(2) <= 0xAE))) || (at(1) == 0x81 && at(2) >= 0xA0 && at(2) <= 0xAF))) i += 2;
    else out += at(0) < 32 || at(0) == 127 ? ' ' : s[i];
  }
  return short_of(out, most);
}

std::string size_words(std::uintmax_t bytes) {
  if (bytes < 1024) return std::format("{} byte{}", bytes, bytes == 1 ? "" : "s");
  double n = double(bytes);
  for (const char* unit : {"KB", "MB", "GB"})
    if (n /= 1024; n < 1000 || unit[0] == 'G') return std::format("{:.{}f} {}", n, n < 9.95 ? 1 : 0, unit);
  return {};
}

int newer(const std::string& a, const std::string& b) {
  const auto parts = [](const std::string& s) {
    std::vector<int> out;
    for (std::size_t from = 0; from <= s.size();) {
      const std::size_t end = std::min(s.find('.', from), s.size());
      const auto n = number(s.substr(from, end - from));
      if (!n) return std::vector<int>{};
      out.push_back(*n), from = end + 1;
    }
    while (!out.empty() && out.back() == 0) out.pop_back(); // 1.2 and 1.2.0 are one
    return out;
  };
  const std::vector<int> x = parts(a), y = parts(b);
  return x.empty() || y.empty() || x == y ? 0 : x > y ? 1 : -1;
}

// ---- the folder ----

Folder::Folder(fs::path where, std::function<void()> step) : _where(std::move(where)), _step(std::move(step)) {}

App* Folder::named(const std::string& name) {
  const auto at = std::ranges::find_if(_all, [&](const App& a) { return same_name(a.name, name); });
  return at == _all.end() ? nullptr : &*at;
}

bool Folder::there(const App& app, const Version& v) const {
  std::error_code none;
  return v && fs::is_regular_file(library_of(app, v), none);
}

bool Folder::gone(const fs::path& what, std::string* why) const {
  std::error_code bad;
  about_to();
  fs::remove_all(what, bad);
  return !bad || (*why = utf8(what) + " could not be taken away: " + bad.message(), false);
}

void Folder::clear() {
  _all.clear();
  std::error_code none;
  std::string ignored;
  std::vector<fs::path> found;
  for (const auto& each : fs::directory_iterator(_where, none)) found.push_back(each.path());
  std::ranges::sort(found);
  for (const fs::path& each : found) {
    const std::string name = utf8(each.filename());
    if (name.starts_with(".new-") || name.starts_with(".gone-") || name.starts_with(".fetched-")) {
      (void)gone(each, &ignored);
      continue;
    }
    const auto text = good_name(name) ? read_file(each / "app.json") : std::nullopt;
    if (!text) continue; // not ours
    App a{.name = name};
    if (const auto all = Kept::from_text(*text); all && all->map()) {
      a.now = version_at(*all, "now"), a.before = version_at(*all, "before"), a.next = version_at(*all, "next"), a.closed = text_at(*all, "closed"), a.denied = text_at(*all, "denied");
      const Kept* as = all->find("as_it_was");
      a.as_it_was = as && as->as_bool().value_or(false), a.copy = text_at(*all, "copy");
      if (a.copy.find_first_not_of("0123456789Z-") != std::string::npos) a.copy.clear(); // it is to be a folder's name, and leads nowhere else
    }
    const auto whole = [](const Version& v) { return !v || (!v.library.empty() && utf8(path_of(v.library).filename()) == v.library && (v.other.empty() || utf8(path_of(v.other).filename()) == v.other)); };
    if ((!a.now && !a.next) || !whole(a.now) || !whole(a.before) || !whole(a.next)) a = App{.name = name, .trouble = "what " + utf8(each / "app.json") + " says of it cannot be read"};
    else tidy(a);
    _all.push_back(std::move(a));
  }
}

void Folder::tidy(const App& app) const {
  std::error_code none;
  std::string ignored;
  std::vector<fs::path> old;
  for (const auto& each : fs::directory_iterator(_where / app.name, none)) {
    const std::string name = utf8(each.path().filename());
    const auto n = number(name), kept = name.starts_with("kept-") ? number(name.substr(5)) : std::nullopt;
    const bool named = n && *n != 0 && (*n == app.now.n || *n == app.before.n || *n == app.next.n);
    const bool wanted = kept && *kept != 0 && (*kept == app.before.n || *kept == app.now.n);
    if ((n && !named) || (name.starts_with("kept-") && !wanted) || name == "app.json.new") old.push_back(each.path());
  }
  for (const fs::path& each : old) (void)gone(each, &ignored);
}

namespace {
std::atomic<int> staged_ones = 0; ///< each that is made ready has a folder of its own
} // namespace

Unpacked Folder::unpack(const fs::path& zip, std::stop_token stop) const {
  Unpacked u;
  const fs::path staged = _where / std::format(".new-{}", ++staged_ones);
  const auto no = [&](std::string why) {
    std::string ignored;
    (void)gone(staged, &ignored);
    return Unpacked{.why = std::move(why)};
  };
  std::ifstream in(zip, std::ios::binary);
  if (!in) return {.why = "it cannot be read"};
  std::string why;
  const auto all = zip::list(in, {}, &why);
  if (!all) return {.why = why};

  // One folder, called as the application is, with its library in it. Boxed where that is there: the same file for every
  // system, and it can do no harm to what is the person's.
  std::map<std::string, const zip::Entry*> files;
  for (const zip::Entry& each : *all) {
    const std::string top = each.name.substr(0, each.name.find('/'));
    if (u.name.empty()) u.name = top;
    if (top != u.name || (top == each.name && !each.folder)) u.name = "/"; // more than one
    if (!each.folder) files[each.name] = &each;
  }
  const auto has = [&](const std::string& ending) { return good_name(u.name) && files.contains(u.name + "/" + u.name + ending); };
  if (!has(".wasm") && !has(native)) {
    if (has(native_elsewhere)) return {.why = "it was built for another system than this one, and is not boxed"};
    return {.why = "it is no built piece: that is one folder, `<name>`, with `<name>.wasm` in it, or `<name>" + std::string(native) + "`"};
  }
  Version& v = u.version;
  v.n = 1, v.library = u.name + (has(".wasm") ? ".wasm" : native), v.from = line_of(utf8(zip.filename()), 80), v.sum = loom::file_content_id_or_empty(utf8(zip));

  std::error_code bad;
  about_to();
  fs::remove_all(staged, bad);
  fs::create_directories(staged / "1", bad);
  if (bad) return no(utf8(staged) + " could not be made: " + bad.message());
  for (const zip::Entry& each : *all) {
    if (stop.stop_requested()) return no("the session ended meanwhile");
    if (each.name == u.name) continue;
    const fs::path to = staged / "1" / path_of(each.name.substr(u.name.size() + 1));
    if (each.folder) {
      fs::create_directories(to, bad);
      continue;
    }
    // Read by us, and shown to the person, so it is held to what such a thing is; all else goes to the disk as it comes.
    const bool of_itself = each.name == u.name + "/piece.json";
    if (of_itself && each.size > most_of_itself) return no(std::format("its piece.json is larger than {} KB", most_of_itself >> 10));
    std::string says;
    about_to();
    fs::create_directories(to.parent_path(), bad);
    const auto from_zip = [&](const zip::Taker& put) {
      const auto here = [&](std::string_view more) {
        if (of_itself) says += more;
        return put(more);
      };
      return zip::unpack(in, each, here, &why, stop);
    };
    // Which letters are one to this disk is the disk's to say, and so are the short names it makes of long ones.
    if (fs::exists(to, bad)) return no("'" + each.name + "' stands for the same file on this PC as another in it");
    if (!write_to(to, from_zip))
      return no(stop.stop_requested() ? "the session ended meanwhile" : why.empty() ? "'" + each.name + "' could not be written: is the disk full?" : why);
    if (of_itself) {
      const Kept row = Kept::from_text(says).value_or(Kept{});
      if (const std::string name = text_at(row, "name"); !name.empty() && name != u.name) return no("its folder is called '" + u.name + "', and it calls itself '" + line_of(name, 64) + "'");
      if (const std::string version = text_at(row, "version"); good_version(version)) v.version = version;
      v.about = line_of(text_at(row, "about"), 200), v.source = line_of(text_at(row, "source"), 300);
    }
  }
  u.in = staged;
  v.build = loom::file_content_id_or_empty(utf8(staged / "1" / v.library)), v.boxed = is_boxed(staged / "1" / v.library);
  if (has(".wasm") && has(native)) v.other = u.name + native, v.other_build = loom::file_content_id_or_empty(utf8(staged / "1" / v.other)); // it runs once its person lets it out of its box
  if (v.build.empty() || v.sum.empty() || (!v.other.empty() && v.other_build.empty())) return no("what was unpacked cannot be read");
  return u;
}

std::string own_number(const Version& v) {
  if (v.version.empty()) return "2";
  if (!v.own) return v.version + ".1";
  std::size_t at = v.version.size();
  while (at > 0 && v.version[at - 1] >= '0' && v.version[at - 1] <= '9') --at;
  const auto n = number(v.version.substr(at));
  return n && *n < 1'000'000'000 ? v.version.substr(0, at) + std::to_string(*n + 1) : v.version + "-2";
}

Unpacked Folder::once_more(const App& app, const std::vector<Another>& others) const {
  Unpacked u{.name = app.name, .version = app.now, .in = _where / std::format(".new-{}", ++staged_ones)};
  const auto no = [&](std::string why) { return leave(u), Unpacked{.why = std::move(why)}; };
  const fs::path in = u.in / "1";
  std::error_code bad;
  about_to();
  fs::remove_all(u.in, bad);
  fs::create_directories(u.in, bad);
  if (!bad) fs::copy(folder_of(app, app.now), in, fs::copy_options::recursive, bad);
  if (bad) return no("its files could not be copied: " + bad.message());
  Version& v = u.version;
  v.version = own_number(app.now), v.n = 1, v.own = true, v.from = "its own text, changed here";
  // Two that have the same files are one: each is called by its own.
  std::string all = v.build;
  for (const Another& each : others) {
    const fs::path to = in / path_of(each.file);
    about_to();
    if (!each.bytes) fs::remove(to, bad);
    if (!each.bytes ? bool(bad) : (fs::create_directories(to.parent_path(), bad), !put_file(to, *each.bytes))) return no("'" + each.file + "' could not be written: is the disk full?");
    all += " " + (each.bytes ? loom::file_content_id_or_empty(utf8(to)) : "none");
  }
  // What it says of itself has the number too, for whoever hands the folder on.
  std::ifstream said(in / "piece.json", std::ios::binary);
  if (auto row = Kept::from_text(std::string(std::istreambuf_iterator<char>(said), {})); row && row->map()) {
    said.close();
    (*row)["version"] = v.version;
    if (!put_file(in / "piece.json", row->to_text())) return no("its piece.json could not be written: is the disk full?");
  }
  if (!put_file(u.in / "is", all)) return no("it could not be written: is the disk full?");
  v.sum = loom::file_content_id_or_empty(utf8(u.in / "is")), v.build = loom::file_content_id_or_empty(utf8(in / v.library));
  if (v.sum.empty() || v.build != app.now.build) return no("its code was changed after it was put in: `take` its .zip again");
  return u;
}

void Folder::leave(const Unpacked& u) const {
  std::string ignored;
  if (!u.in.empty()) (void)gone(u.in, &ignored);
}

App* Folder::add(Unpacked u, std::string* why) {
  App* had = named(u.name);
  if (!had) {
    std::error_code none;
    if (fs::exists(_where / u.name, none)) return *why = utf8(_where / u.name) + " stands there already, and is no application, as no app.json in it says what it is: move it away, and then this one can be put in", leave(u), nullptr;
    App a{.name = u.name, .next = u.version};
    about_to();
    if (!write_lasting(u.in / "app.json", text_of(a), why)) return leave(u), nullptr;
    about_to();
    if (!moved(u.in, _where / a.name, why)) return leave(u), nullptr; // with its app.json, so that there is never one without
    _all.push_back(std::move(a));
    return &_all.back();
  }
  App a = *had;
  a.next = u.version, a.next.n = std::max({a.now.n, a.before.n, had->next.n}) + 1, a.as_it_was = false, a.copy.clear();
  about_to();
  const bool ok = moved(u.in / "1", folder_of(a, a.next), why) && write(a, why);
  if (ok) *had = std::move(a);
  tidy(*had);
  leave(u);
  return ok ? had : nullptr;
}

bool Folder::write(const App& app, std::string* why) const {
  about_to();
  return write_lasting(_where / app.name / "app.json", text_of(app), why);
}

bool Folder::write_beside(const std::string& name, const std::string& bytes, std::string* why) const {
  about_to();
  return write_lasting(_where / name, bytes, why);
}

void Folder::done_beside(const std::string& name) const {
  std::error_code none;
  about_to();
  fs::remove(_where / name, none);
}

bool Folder::settle(App& app, std::string* why) {
  App a = app;
  a.before = std::exchange(a.now, std::exchange(a.next, Version{}));
  a.closed.clear();
  if (!write(a, why)) return false;
  app = std::move(a);
  tidy(app);
  return true;
}

bool Folder::forget_next(App& app, std::string* why) {
  if (!app.now) return remove(app.name, why);
  App a = app;
  a.next = {}, a.as_it_was = false, a.copy.clear();
  if (!write(a, why)) return false;
  app = std::move(a);
  tidy(app);
  return true;
}

bool Folder::remove(const std::string& name, std::string* why) {
  const App* app = named(name);
  if (!app) return true;
  const fs::path from = _where / app->name, aside = _where / (".gone-" + app->name);
  std::error_code none;
  if (fs::exists(aside, none) && !gone(aside, why)) return false;
  about_to();
  if (fs::exists(from, none) && !moved(from, aside, why)) return false; // in one step: what is left of it then is nobody's
  std::erase_if(_all, [&](const App& a) { return &a == app; });
  std::string later; // what cannot be deleted now goes at the next start
  (void)gone(aside, &later);
  return true;
}

// ---- what it keeps ----

namespace {
constexpr const char* own_spaces = "pieces"; // of the store's, whose others are the guests' and the weaves'

/// A name out of a file's: core/held and core/store write a capital as `^` and its small letter.
std::string name_of(const std::string& file) {
  std::string out;
  for (std::size_t i = 0; i < file.size(); ++i) {
    if (file[i] == '^' && i + 1 < file.size() && file[i + 1] >= 'a' && file[i + 1] <= 'z') out += char(file[++i] - 32);
    else out += file[i];
  }
  return good_name(out) ? out : std::string{};
}

std::uintmax_t size_of(const fs::path& what) {
  std::error_code none;
  if (fs::is_regular_file(what, none)) return fs::file_size(what, none);
  std::uintmax_t all = 0;
  for (const auto& each : fs::recursive_directory_iterator(what, none))
    if (std::error_code bad; each.is_regular_file(bad)) all += each.file_size(bad);
  return all;
}

/// A picture of its window that somebody took: `<name>-<step>-<n>.png`.
bool picture_of(const std::string& name, const std::string& file) {
  if (!file.starts_with(name + "-") || !file.ends_with(".png")) return false;
  const std::string rest = file.substr(name.size() + 1, file.size() - name.size() - 5);
  const std::size_t dash = rest.find('-');
  return dash != std::string::npos && number(rest.substr(0, dash)) && number(rest.substr(dash + 1));
}
} // namespace

std::vector<fs::path> Keeps::all() const {
  std::vector<fs::path> out;
  const std::string file = Held::file_name(_name);
  std::error_code none;
  for (const auto& each : fs::directory_iterator(_home / "held", none)) // with those that were set aside
    if (utf8(each.path().filename()).starts_with(file + ".held")) out.push_back(fs::path("held") / each.path().filename());
  for (const auto& each : fs::directory_iterator(_home / "settings", none)) // what was set of it, and the files before a newer version
    if (const std::string is = utf8(each.path().filename()); is == file + ".txt" || is.starts_with(file + ".before-")) out.push_back(fs::path("settings") / each.path().filename());
  for (const fs::path& each : {fs::path("saves") / file, fs::path("store") / own_spaces / file})
    if (fs::exists(_home / each, none)) out.push_back(each);
  return out;
}

std::uintmax_t Keeps::size() const {
  std::uintmax_t n = 0;
  for (const fs::path& each : all()) n += size_of(_home / each);
  return n;
}

bool Keeps::same_as(const fs::path& copy) const {
  const auto files_in = [](const fs::path& root, const fs::path& each, std::set<fs::path>* out) {
    std::error_code none;
    if (fs::is_regular_file(root / each, none)) out->insert(each);
    for (const auto& in : fs::recursive_directory_iterator(root / each, none))
      if (in.is_regular_file(none)) out->insert(in.path().lexically_relative(root));
  };
  std::set<fs::path> mine, theirs;
  for (const fs::path& each : all()) files_in(_home, each, &mine);
  files_in(copy, "", &theirs);
  return mine == theirs && std::ranges::all_of(mine, [&](const fs::path& each) {
    std::error_code none;
    return fs::file_size(_home / each, none) == fs::file_size(copy / each, none) && read_file(_home / each) == read_file(copy / each);
  });
}

bool Keeps::copy_to(const fs::path& to, std::string* why) const {
  fs::path part = to;
  part += ".part";
  std::error_code bad;
  fs::remove_all(part, bad), fs::create_directories(part, bad);
  for (const fs::path& each : all()) {
    fs::create_directories((part / each).parent_path(), bad);
    if (!bad) fs::copy(_home / each, part / each, fs::copy_options::recursive, bad);
    if (bad) return *why = "what it keeps could not be copied: " + bad.message(), fs::remove_all(part, bad), false;
  }
  for (const auto& each : fs::recursive_directory_iterator(part, bad))
    if (std::error_code none; each.is_regular_file(none)) settled(each.path());
  fs::remove_all(to, bad);
  return moved(part, to, why);
}

bool Keeps::put_back(const fs::path& from, const std::function<void()>& step, std::string* why, bool settings) const {
  std::error_code bad;
  if (!fs::is_directory(from, bad)) return *why = "there is no copy of what it kept", false;
  // What is kept now goes aside first, whole, and comes back when the rest cannot be done: another program may hold one of the files.
  fs::path aside = from;
  aside += ".now";
  fs::remove_all(aside, bad);
  std::vector<fs::path> those = all();
  const auto is_set = [](const fs::path& each) { return *each.begin() == "settings"; };
  if (!settings) std::erase_if(those, is_set);
  // What was set aside beside its state, as it could not be read then, is no part of what it goes on with, and has no other place.
  const fs::path state = fs::path("held") / (Held::file_name(_name) + ".held");
  std::erase_if(those, [&](const fs::path& each) { return each.parent_path() == "held" && each != state; });
  std::size_t gone = 0;
  const auto undo = [&](const std::string& words) {
    std::error_code none;
    while (gone-- > 0) fs::rename(aside / those[gone], _home / those[gone], none);
    return *why = words + ": " + bad.message() + ". What it keeps now is as it was", false;
  };
  step();
  for (const fs::path& each : those) {
    fs::create_directories((aside / each).parent_path(), bad);
    if (!bad) fs::rename(_home / each, aside / each, bad);
    if (bad) return undo(utf8(_home / each) + " could not be put aside");
    ++gone;
  }
  step();
  for (const auto& each : fs::directory_iterator(from, bad)) {
    const fs::path name = each.path().filename();
    if (settings || !is_set(name)) fs::copy(each.path(), _home / name, fs::copy_options::recursive | fs::copy_options::overwrite_existing, bad);
    if (bad) break;
  }
  if (bad) {
    std::error_code none;
    for (const fs::path& each : all()) // what came back by then
      if (settings || !is_set(each)) fs::remove_all(_home / each, none);
    return undo("what it kept could not be put back");
  }
  fs::remove_all(aside, bad); // or at the next start (`tidy`)
  return true;
}

bool Keeps::unset(std::string* why) const {
  std::error_code bad;
  for (const fs::path& each : all())
    if (*each.begin() == "settings" && (fs::remove(_home / each, bad), bad)) return *why = utf8(_home / each) + " could not be taken away: " + bad.message(), false;
  return true;
}

bool Keeps::remove(std::string* why) const {
  std::error_code bad;
  std::vector<fs::path> those = all();
  for (const auto& each : fs::directory_iterator(_home / "pictures", bad))
    if (picture_of(_name, utf8(each.path().filename()))) those.push_back(fs::path("pictures") / each.path().filename());
  for (const fs::path& each : those)
    if (fs::remove_all(_home / each, bad); bad) return *why = utf8(_home / each) + " could not be deleted: " + bad.message(), false;
  return true;
}

std::vector<std::string> Keeps::names(const fs::path& home) {
  std::set<std::string> out;
  std::error_code none;
  for (const auto& each : fs::directory_iterator(home / "held", none)) {
    const std::string file = utf8(each.path().filename());
    if (const std::size_t at = file.find(".held"); at != std::string::npos) out.insert(name_of(file.substr(0, at)));
  }
  for (const fs::path& in : {home / "saves", home / "store" / own_spaces, home / "copies"})
    for (const auto& each : fs::directory_iterator(in, none))
      if (std::error_code bad; !fs::is_empty(each.path(), bad)) out.insert(name_of(utf8(each.path().filename())));
  out.erase("");
  return {out.begin(), out.end()};
}

} // namespace living::apps
