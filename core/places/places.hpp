#pragma once

// Where applications are to be had: a list of places that comes with WeaverOS (applications/places.json), one that a person
// adds to, and what a place says when it is asked. A place is a repository on GitHub, and what is had from it is what its newest
// release has built: release.json, which is read first, and the .zip that it names. Nobody is asked before somebody asks for it by name.
//
//     const living::places::List all = living::places::read(text, false);
//     const living::places::GitHub there;
//     std::string why;
//     if (const auto r = there.newest("Krealsion/realm", stop, &why); r && there.fetch(*r, file, stop, {}, &why)) take(file);
//
// What the words of a place's maker may do is kept small: they are one line, and what an address is stands in small letters and
// in nothing but ASCII, so that KreaIsion with a large I does not look like krealsion.

#include <fetch.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

namespace living::places {

namespace fs = std::filesystem;

struct Place {
  std::string name;            ///< by which one asks for it, and which its application has
  std::string title, is, kind; ///< for a person; "boxed" or "native", or empty when that is not said
  std::string repo;            ///< "Krealsion/realm", on GitHub
  std::int64_t account = 0;    ///< whose that is, where WeaverOS's own list says it: GitHub's number of the account
  bool own = false;            ///< a person added it
  bool soon = false;           ///< its repository is not public yet: it is had by its name, and shown to nobody
};

struct List {
  std::vector<Place> all;
  std::vector<std::string> troubles; ///< rows that are passed over, and why
  const Place* named(const std::string& name) const; ///< in whatever letters
};

/// `{"form": 1, "all": [{"name": "realm", "title": "The Realm", "is": "...", "kind": "boxed", "repo": "https://github.com/Krealsion/realm", "account": 1831064}]}`
List read(const std::string& text, bool own);
std::string text_of(const std::vector<Place>& all);
/// The list that comes with WeaverOS: applications/places.json, as it was when this was built.
std::string came_with();
/// WeaverOS's tutorial, which is handed out with it as a .zip and is in no list. Its sum (sha256), as it was when this was
/// built; empty: this was built without one, and nothing is known to be it.
inline constexpr const char* tutorial_title = "Grow a plant";
inline constexpr const char* tutorial_is = "The way in: six small things to do, and you know how WeaverOS works.";
std::string tutorial_sum();

/// "Krealsion/realm" out of an address as a person copies one, from its first page or from deeper in. Nothing, and why, for any
/// other address.
std::string repo_of(const std::string& address, std::string* why);
std::string address_of(const std::string& repo); ///< "https://github.com/Krealsion/realm"
std::string shown(const std::string& repo);      ///< "github.com/krealsion/realm": GitHub makes no difference between them
bool same_repo(const std::string& a, const std::string& b);
/// Whether two names that are not one could be taken for each other at a glance: `rea1m` and `realm`, `the-field` and `field`.
bool alike(const std::string& a, const std::string& b);

/// What release.json says, and which release it is in.
struct Release {
  std::string repo, tag;       ///< "v1.2.0"
  std::string files;           ///< the address before each of its files
  std::string name, title, is, version, kind;
  std::string weaveros;        ///< the oldest that it runs in
  std::string file, sha256;    ///< of the .zip
  std::uint64_t bytes = 0;     ///< 0: it does not say
};
/// Nothing, and why, for one that cannot be read, or is of a form that this WeaverOS does not know.
std::optional<Release> release_of(const std::string& text, std::string* why);

/// Whose a repository is. GitHub gives each account and each repository a number that stays when it is called otherwise, and a name that
/// became free is anybody's to take: who has it then has another number.
/// https://docs.github.com/en/rest/users/users#get-a-user-using-their-id
struct Whose {
  std::int64_t account = 0, repository = 0;
};
/// Out of what it answers about this repository. Nothing for an answer about another, or one with no such number in it.
std::optional<Whose> whose_in(const std::string& text, const std::string& repo);

/// WeaverOS itself is a repository there, too. Its release has no release.json: which files it has, and their sums, stands in SHA256SUMS.
inline constexpr const char* weaveros_repo = "Krealsion/WeaverOS";
/// GitHub's number of the account that WeaverOS is from. A newer WeaverOS is taken from this account and from no other, whatever is at that address.
/// Should WeaverOS move to another account, a version that is still in this one has to have the new number in it first. kit/newer reads it here.
inline constexpr std::int64_t weaveros_account = 1831064;
/// Whether the first version comes after the second.
bool later(const std::string& a, const std::string& b);
/// The file of it that ends so (`windows-x64-setup.exe`), with its version and its sum. Nothing, and why, when it is not in these rows.
std::optional<Release> weaveros_in(const std::string& sums, const std::string& ends, std::string* why);

class GitHub {
public:
  /// `stand_in`: for a check, whose own server on this PC stands for every address: `<stand_in>/github.com/Krealsion/realm/...`.
  explicit GitHub(std::string stand_in = {}) : _stand_in(std::move(stand_in)) {}
  /// The newest release of it, or why there is none, in words for a person.
  /// `moved`: what stands for that address now, when it is another.
  std::optional<Release> newest(const std::string& repo, std::stop_token stop, std::string* why, std::string* moved = nullptr) const;
  /// Whose it is now. Of these questions GitHub answers sixty an hour to a network from which nobody has signed in, so it is asked where something is taken
  /// in, and not where somebody only looks.
  std::optional<Whose> whose(const std::string& repo, std::stop_token stop, std::string* why) const;
  /// WeaverOS's own, from the account that it is from, by whatever name that goes now. Of one that is later than `have` it is asked whose page that
  /// is: another account's is none, and `why` says so; `unsaid`: why it could not be found out, and then whoever goes on has to have a person's yes
  /// to just that. `notes`: its CHANGELOG.md, or empty.
  std::optional<Release> newest_weaveros(const std::string& ends, const std::string& have, std::stop_token stop, std::string* why, std::string* unsaid, std::string* notes = nullptr) const;
  /// Its .zip into this file: whole, and the one whose sum the release names, or not there. `heard`: how much has come.
  bool fetch(const Release& r, const fs::path& to, std::stop_token stop, const std::function<void(std::uint64_t)>& heard, std::string* why) const;

private:
  struct Got;
  Got follow(const std::string& repo, std::string address, living::fetch::Question q) const;
  /// That file of the newest release; `none`: what is said when the release has no such file.
  std::optional<Got> in_newest(const std::string& repo, const char* file, const std::string& none, std::stop_token stop, std::string* why, std::string* moved = nullptr) const;
  bool of_that(Release& r, const std::string& repo, const std::string& at, std::string* why) const;
  std::string _stand_in;
};

/// The largest .zip that is fetched, which is as large as `take` takes.
inline constexpr std::uint64_t most = 1ull << 30;

} // namespace living::places
