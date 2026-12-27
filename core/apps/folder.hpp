#pragma once

// The applications that are installed: a folder each in `<home>/apps`, and in it a folder for each version that is
// there and one file, `app.json`, that says which of them is which. What runs is the session's to know (session/apps.cpp),
// and what an application is, which version it has and who put it in is known here and nowhere else.
//
//     <home>/apps/garden/app.json
//                        /1/garden.wasm, assets, README.txt ...     the version before
//                        /2/garden.wasm ...                         the one there is
//
// What each of them kept stands in <home>/copies (copies.hpp). WeaverOS 0.1.0 had one copy of it here, as `kept-1`, which is still gone back to.
//
// Nothing is changed in place. A version is unpacked beside, moved in whole, and there from the moment on that
// app.json names it, which is written whole or not at all. So whenever the power goes, what is found is the one state or the
// other; what no app.json names is cleared away at the next start (`clear`).

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

namespace living::apps {

namespace fs = std::filesystem;

/// One version of an application: what its .zip said of it, in its maker's words, and where it came from.
struct Version {
  int n = 0;                          ///< its folder; 0: there is none
  std::string version, about, source; ///< as its maker wrote them, or empty
  std::string library, build;         ///< its file's name, and which build that is, as Loom names one
  bool boxed = false;
  std::string other, other_build;     ///< the second one that it brought, for the box or without one, and which build that is; empty where it brought one alone
  std::string from, sum;              ///< the .zip's name, and its bytes' name
  std::string repo, release;          ///< where it was fetched, "Krealsion/realm" on GitHub, and out of which release there; empty: somebody gave the .zip
  std::int64_t account = 0, repository = 0; ///< whose that was then, by the numbers that GitHub gives, which stay when a name changes; 0: that is not known
  std::string unsaid;                 ///< why the number could not be had, in words for a person
  std::string by, at;                 ///< who put it in, and when
  bool own = false;                   ///< made here, out of the one before it, by whoever changed its text
  explicit operator bool() const { return n != 0; }
  /// "1.2", or for one that says no version which build it is.
  std::string called() const { return version.empty() ? "build " + build.substr(0, 8) : version; }
};

struct App {
  std::string name;
  Version now, before;
  Version next;           ///< it waits for the person, or for being loaded; nothing else speaks of it
  bool as_it_was = false; ///< what it kept as it left that version is to be put back, once it runs again
  std::string copy;       ///< and which of those that were set aside that is (copies.hpp); empty: the one that WeaverOS 0.1.0 made
  std::string closed;     ///< since when it is closed; empty: it is not
  std::string denied;     ///< the build of a newer one that its person said no to; the sum of its .zip, where that has the code of the one there is
  bool refused(const Version& v) const { return !denied.empty() && (denied == v.build || denied == v.sum); }
  std::string trouble;    ///< app.json cannot be read, and why: nothing is done with it
};

/// Which of two versions is the newer: more than 0 when `a` is, less when `b` is, 0 when that cannot be told.
int newer(const std::string& a, const std::string& b);

/// The number of a person's own next version of `v`: between its maker's, so that their next one is newer than it. Out of 1.0 comes
/// 1.0.1, and out of that 1.0.2. "2" for what has none, and with "-2" behind it for what ends in no number.
std::string own_number(const Version& v);

/// What was in a .zip, unpacked and not yet anybody's.
struct Unpacked {
  std::string name; ///< of the application: its one folder's
  Version version;
  fs::path in;      ///< the folder it lies in, under `1`
  std::string why;  ///< it is none, and why; everything else is empty then
};

class Folder {
public:
  /// `step` is called before each change to the disk (`about_to`).
  explicit Folder(fs::path where, std::function<void()> step = {});

  /// What is left of what was cut short is taken away, and every app.json is read. Once, as the session begins.
  void clear();
  const std::vector<App>& all() const { return _all; }
  /// By its name, in whatever letters.
  App* named(const std::string& name);
  const App* named(const std::string& name) const { return const_cast<Folder*>(this)->named(name); }

  /// Unpack this .zip beside the others. It touches nothing that another call reads, so it may run on a thread of its own.
  Unpacked unpack(const fs::path& zip, std::stop_token stop = {}) const;
  /// One of its files, by its path in it; without bytes it is left out.
  struct Another {
    std::string file;
    std::optional<std::string> bytes;
  };
  /// The version there is now once more, as a person's own next one, with some of its files as they say. It lies beside the others as
  /// what `unpack` gives does, and may be made on a thread of its own as well.
  Unpacked once_more(const App& app, const std::vector<Another>& others) const;
  void leave(const Unpacked& u) const; ///< it is not wanted after all
  /// It is `name`'s `next` from now on, in the place of one that was. Null, and why, when it could not be.
  App* add(Unpacked u, std::string* why);
  /// `next` is the one there is now, and what was is the one before; what is older goes.
  bool settle(App& app, std::string* why);
  /// Nothing came of `next`. Without another version nothing is left of the application.
  bool forget_next(App& app, std::string* why);
  /// app.json, as `app` says.
  bool write(const App& app, std::string* why) const;
  /// All of it goes.
  bool remove(const std::string& name, std::string* why);

  fs::path folder_of(const App& app, const Version& v) const { return _where / app.name / std::to_string(v.n); }
  fs::path library_of(const App& app, const Version& v) const { return folder_of(app, v) / v.library; }
  fs::path kept_as(const App& app, const Version& v) const { return _where / app.name / ("kept-" + std::to_string(v.n)); }
  bool there(const App& app, const Version& v) const; ///< whether its library is
  const fs::path& where() const { return _where; }

  /// A change to the disk comes now: for a test that ends there. Said here before each, and by whoever makes one that
  /// goes with them.
  void about_to() const {
    if (_step) _step();
  }
  /// A file of whoever has this folder, beside the applications: what is under way, for the next start.
  bool write_beside(const std::string& name, const std::string& bytes, std::string* why) const;
  void done_beside(const std::string& name) const;

private:
  void tidy(const App& app) const; ///< what no app.json names
  bool gone(const fs::path& what, std::string* why) const;
  fs::path _where;
  std::function<void()> _step;
  std::vector<App> _all;
};

/// What something called `name` keeps in a session's home: its state (`held`), its saves (`saves`) and its own space
/// (`store`). They stay when it is closed, and are found again by its name alone.
class Keeps {
public:
  Keeps(fs::path home, std::string name) : _home(std::move(home)), _name(std::move(name)) {}
  std::uintmax_t size() const;
  bool nothing() const { return all().empty(); }
  /// Whether that copy has the very same, byte for byte.
  bool same_as(const fs::path& copy) const;
  /// All of it, copied into this folder: whole, or not there.
  bool copy_to(const fs::path& to, std::string* why) const;
  /// What was copied, in the place of what is kept now; the pictures of its window, of which no copy is made, stay, and so does what was set aside
  /// beside its state (`jar.held.refused-...`). When it
  /// cannot be done nothing is changed. It can be done twice, for one that was cut short. `step` is called
  /// before each of its two changes to the disk. `settings`: also what somebody set of it, and else that stays as it is now.
  bool put_back(const fs::path& from, const std::function<void()>& step, std::string* why, bool settings = true) const;
  bool unset(std::string* why) const;  ///< what was set of it goes, of which there is a copy
  bool remove(std::string* why) const; ///< all of it, and the pictures of its window
  /// Every name that something is kept under.
  static std::vector<std::string> names(const fs::path& home);

private:
  std::vector<fs::path> all() const; ///< each file and folder that is its own, from the home
  fs::path _home;
  std::string _name;
};

/// A folder that is whole, in one step to where it belongs. Tried for a second, as another program may look at what was just written.
bool moved_whole(const fs::path& from, const fs::path& to, std::string* why);
/// On the disk before this returns, whole, and in the place of what was there.
bool write_lasting(const fs::path& file, const std::string& bytes, std::string* why);
/// "1.2 KB"
std::string size_words(std::uintmax_t bytes);
/// What a maker wrote, as one line of so many letters at most, with nothing in it that is not seen or turns words
/// around: it is shown to the person as they are asked.
std::string line_of(const std::string& words, std::size_t most);

} // namespace living::apps
