#pragma once

// The session's mail, `living.mail`: letters between the session's guests, pieces and weaves, so
// an agent hears what is for it while it works, and finds it again after it was away. Who wrote a
// letter is told by who sent it, as the session knows the sender (the guest its door let in, the
// piece or weave it loaded), never by anything in the letter.
//
// A letter goes `to` one name, to several (`ada,grace`), or to `all`. One with an `about` is in a
// conversation of that name, which anyone may read whole and join by writing into it; one without
// is for its readers only. Names that differ in capitals alone are one: a letter is written down as
// to whom its readers are called here, and Posted says so when nobody is called that.
//
// That a letter was kept is published as Kept, said as `living.mail`, with who it is from and to
// and never its words. A weave that brings letters to someone who is no reader here asks for the
// letter with Hand, which is given only when the letter names someone the session has no reader
// for (no guest in its guests file, no piece, no weave, and not `all`); it then says Taken, and its
// words are in what the letter's writer is told.
//
// Post is answered by Posted, Take and Unread by Letters. The session keeps a cursor for each
// reader: `Take{since = -1}` hands over what is past it and moves it, so a reader's unread letters
// are known to the session, not only to the reader, and `Unread` says them without moving it, with
// the letters the reader wrote that someone it named has not read yet. Letters and cursors are kept
// on disk (`<home>/mail/`), the newest `PostOffice::kKept` letters, so they outlive a core handed
// over and a session started again.

#include <zengine/messages.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace living::mail {

inline constexpr const char* role = "living.mail";

/// A letter. `n` counts every letter this session's mail has kept, from 1; `at` is local time.
struct Letter {
  std::int64_t n = 0;
  std::string from, to, about, text, at;
  ZENGINE_SHAPE(Letter, "living.mail.Letter", 1, ZEN_FIELDS(n, from, to, about, text, at));
};

/// Send a letter. Answered by Posted once it is on the disk.
struct Post {
  std::string to, about, text;
  std::int64_t tag = 0; ///< said back in the answer, to tell answers apart
  ZENGINE_SHAPE(Post, "living.mail.Post", 1, ZEN_FIELDS(to, about, text, tag));
};

struct Posted {
  std::int64_t tag = 0, n = 0; ///< `n`: the letter's number, 0 when it was refused
  bool ok = false;
  std::string words;
  ZENGINE_SHAPE(Posted, "living.mail.Posted", 1, ZEN_FIELDS(tag, n, ok, words));
};

/// The same, with a mark on it: it calls whoever it names, and does not wait until they look. It is a letter all the same, so
/// one who knows nothing of alerts finds it with the others. Whether it is shown to the person as one is theirs to say, and
/// their terminal's to do. It goes to somebody by name, never to `all`. Answered by Posted.
struct PostAlert {
  std::string to, about, text;
  std::int64_t tag = 0;
  ZENGINE_SHAPE(PostAlert, "living.mail.PostAlert", 1, ZEN_FIELDS(to, about, text, tag));
};

/// The alerts that the asker was sent, and those that it sent, of the letters that are kept: a row for each whom one names.
/// Answered by Alerts, the oldest first. A guest that `hears` is told from then on, until its connection ends: AlertCame of each
/// that is for it, and AlertSeen of each that it sent, or that was seen by itself at another terminal. Nobody else is, as one
/// who knows none of these would take them for somebody's words.
struct LookAlerts {
  bool hears = false;
  std::int64_t tag = 0;
  ZENGINE_SHAPE(LookAlerts, "living.mail.LookAlerts", 1, ZEN_FIELDS(hears, tag));
};
struct Alert {
  std::int64_t n = 0;                      ///< the letter's number
  std::string from, to, about, text, at;
  std::string seen;                        ///< when `to` had seen it, or nothing
  ZENGINE_SHAPE(Alert, "living.mail.Alert", 1, ZEN_FIELDS(n, from, to, about, text, at, seen));
};
struct Alerts {
  std::int64_t tag = 0;
  std::vector<Alert> all;
  std::string words;
  ZENGINE_SHAPE(Alerts, "living.mail.Alerts", 1, ZEN_FIELDS(tag, all, words));
};

struct AlertCame {
  std::int64_t n = 0;
  std::string from, text;
  ZENGINE_SHAPE(AlertCame, "living.mail.AlertCame", 1, ZEN_FIELDS(n, from, text));
};

/// From one whom alert `n` names: it was seen. Answered by Posted.
struct SeeAlert {
  std::int64_t n = 0, tag = 0;
  ZENGINE_SHAPE(SeeAlert, "living.mail.SeeAlert", 1, ZEN_FIELDS(n, tag));
};
struct AlertSeen {
  std::int64_t n = 0;
  std::string by, at;
  ZENGINE_SHAPE(AlertSeen, "living.mail.AlertSeen", 1, ZEN_FIELDS(n, by, at));
};

/// The letters after number `since`: with no `about`, those the asker may read (to it, to all, or
/// written by it); with one, that whole conversation. `since = -1`: after the asker's cursor, which
/// then moves past what was handed over. Answered by Letters.
struct Take {
  std::int64_t since = 0;
  std::string about;
  std::int64_t tag = 0;
  ZENGINE_SHAPE(Take, "living.mail.Take", 1, ZEN_FIELDS(since, about, tag));
};

/// What waits for the asker past its cursor, but what it wrote itself, its cursor left where it is; and in `words`, the
/// letters it wrote that someone it named has not read yet ("#5 by grace"). Answered by Letters.
struct Unread {
  std::int64_t tag = 0;
  ZENGINE_SHAPE(Unread, "living.mail.Unread", 1, ZEN_FIELDS(tag));
};

/// From a guest, on a connection it keeps open: tell it of each letter for it as that comes, by Arrived.
/// `wakes`: it is read then, and not only when its reader next looks; who writes is told so. Answered by
/// Listening.
struct Listen {
  bool wakes = false;
  std::int64_t tag = 0;
  ZENGINE_SHAPE(Listen, "living.mail.Listen", 1, ZEN_FIELDS(wakes, tag));
};
struct Listening {
  std::int64_t tag = 0;
  std::int64_t unread = 0; ///< how many wait for it already
  bool ok = false;
  std::string words;
  ZENGINE_SHAPE(Listening, "living.mail.Listening", 1, ZEN_FIELDS(tag, unread, ok, words));
};
/// To a guest that listens: a letter for it. It is unread until it is taken.
struct Arrived {
  std::int64_t n = 0;
  std::string from, about, text;
  bool from_person = false; ///< the guests file says that its writer is a person
  ZENGINE_SHAPE(Arrived, "living.mail.Arrived", 1, ZEN_FIELDS(n, from, about, text, from_person));
};

/// A letter was kept: published to every weave that hears it. Its words are not in it.
struct Kept {
  std::int64_t n = 0;
  std::string from, to, about;
  ZENGINE_SHAPE(Kept, "living.mail.Kept", 1, ZEN_FIELDS(n, from, to, about));
};

/// From a weave, at once on hearing Kept: letter `n`, to bring to someone it names who is no
/// reader here. Answered by Handed, said as `living.mail`.
struct Hand {
  std::int64_t n = 0;
  ZENGINE_SHAPE(Hand, "living.mail.Hand", 1, ZEN_FIELDS(n));
};

/// The letter, when `ok`; else its number alone, and why not.
struct Handed {
  bool ok = false;
  Letter letter;
  std::string words;
  ZENGINE_SHAPE(Handed, "living.mail.Handed", 1, ZEN_FIELDS(ok, letter, words));
};

/// From a weave, at once on being handed letter `n`: it was brought to `who`, one the letter names
/// who is no reader here, and how, in words that end "letter 5 kept, and ...".
struct Taken {
  std::int64_t n = 0;
  std::string who, words;
  ZENGINE_SHAPE(Taken, "living.mail.Taken", 1, ZEN_FIELDS(n, who, words));
};

struct Letters {
  std::int64_t tag = 0;
  std::int64_t next = 0; ///< ask again with this as `since` for what is newer
  std::vector<Letter> letters;
  std::string words;
  ZENGINE_SHAPE(Letters, "living.mail.Letters", 1, ZEN_FIELDS(tag, next, letters, words));
};

/// Whether `reader` may read `l` without naming its conversation.
bool for_reader(const Letter& l, const std::string& reader);
/// The names a letter's `to` says: split at commas and spaces.
std::vector<std::string> names_in(const std::string& to);
/// `to` with each of its names as `written` gives it, and what is between them as it was.
std::string with_names(const std::string& to, const std::function<std::string(const std::string&)>& written);

/// The letters, kept in `<folder>/letters.json`.
class PostOffice {
public:
  static constexpr std::size_t kKept = 2000;      ///< the newest kept; older ones go
  static constexpr std::size_t kTaken = 200;      ///< the most one Take hands back
  static constexpr std::size_t kLongest = 64000;  ///< a letter's text, in bytes
  static constexpr std::size_t kAround = 2000;    ///< its `to` and its `about`, each

  explicit PostOffice(std::filesystem::path folder);

  /// Keep a letter from `from`; its number, or 0 with `words` saying why not.
  std::int64_t post(const std::string& from, const Post& p, const std::string& at,
                    std::string* words, bool alert = false);
  /// Those that `reader` was sent, and those it sent; at most the newest `kAlerts`.
  static constexpr std::size_t kAlerts = 100;
  Alerts alerts(const std::string& reader, std::int64_t tag) const;
  /// `reader` has seen alert `n`: who wrote it, or nothing with `words` saying why not. `first`: they had not until now.
  std::string see(const std::string& reader, std::int64_t n, const std::string& at, std::string* words, bool* first);
  /// `t.since == -1` reads from `reader`'s cursor and moves it (written to the disk).
  Letters take(const std::string& reader, const Take& t);
  /// Past `reader`'s cursor, not moving it; `words` names its letters others have not read.
  Letters unread(const std::string& reader, std::int64_t tag) const;
  std::int64_t last() const { return _last; }
  /// Letter `n`, while it is kept.
  const Letter* letter(std::int64_t n) const;
  /// Where `reader` is. One whose name was written otherwise until now goes on from there.
  std::int64_t cursor(const std::string& reader) const;
  /// What is wrong with the letters on the disk, or was when they were read; empty when nothing.
  const std::string& trouble() const { return _trouble; }

private:
  /// The letters read, or none there; false while they are there and cannot be read.
  bool ready();
  bool _ready = false;
  std::string _trouble;
  Letters looked(const std::string& reader, const Take& t) const;
  /// Where the cursor of just this spelling is.
  std::int64_t at(const std::string& name) const;
  /// Whether `reader` has been handed `l`, or wrote it, and is past it.
  bool taken(const Letter& l, const std::string& reader) const;
  bool write(std::string* words) const;
  std::filesystem::path _folder;
  std::vector<Letter> _letters;
  std::map<std::int64_t, std::map<std::string, std::string>> _alerts; ///< by number: which of them are one, and who saw it when
  std::vector<std::pair<std::string, std::int64_t>> _cursors; ///< each reader's, by name
  std::int64_t _last = 0;
};

} // namespace living::mail
