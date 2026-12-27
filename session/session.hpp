#pragma once

// The living session: one Loom host that stays up for the makers who come and go. It holds many
// pieces at once, each a zengine game built as a weave library and shown in a window of its own;
// guests named in its guests file reach it through its door and speak to its desk; and what they
// load runs once the person has allowed it, or, in developer mode, at once, saying so each time.

#include "approvals.hpp"
#include "gate.hpp"
#include "held_by_hand.hpp"
#include "living.hpp"
#include "pace.hpp"
#include "root.hpp"
#include "system.hpp"
#include "weaves.hpp"

#include <clock.hpp>
#include <folder.hpp>
#include <copies.hpp>
#include <places.hpp>
#include <held.hpp>
#include <options.hpp>
#include <screen.hpp>
#include <shelf.hpp>
#include <sounder.hpp>
#include <watch.hpp>

#include <space.hpp>
#include <store.hpp>
#include <log.hpp>
#include <mail.hpp>
#include <zen/bridge/server.hpp>
#include <zen/host/authority.hpp>
#include <zen/host/reactor.hpp>
#include <zen/kernel/kernel.hpp>

#include <atomic>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace living {

namespace fs = std::filesystem;
class Session;

/// A piece stands at this and its name.
inline constexpr const char* piece_role_prefix = "living.piece.";

/// The name the session's own core is decided about under.
inline constexpr const char* core_artifact = "living.core";

/// Seconds that a piece's step takes.
inline constexpr double dt = 1.0 / 60;

/// Someone the guests file names.
struct Guest {
  std::string credential;        ///< its secret, or
  std::string fingerprint;       ///< the SHA-256 of it, when only the guest itself keeps it
  bool person = false;           ///< not an agent: may hold agents, and has a log of their own
  std::set<std::string> readers; ///< who else may read that log
};
/// An agent that a person holds; "all" is every one.
struct HeldBack {
  std::string name, by, why, at;
};
/// A library that is another than the one that runs, as it was at the last look. It is taken once it is the same at two
/// looks and nobody has it open to write into, so that one that is still being written is left be: a PC gives half of it to
/// whoever asks, however long whoever writes it is held up, and between two writers it is let go for a moment.
struct Newer {
  fs::file_time_type stamp{};
  std::uintmax_t size = 0;
  bool stands(const fs::path& file, fs::file_time_type now, std::uintmax_t large) {
    if (size == large && stamp == now && !written_to(file)) return size = 0, true;
    return stamp = now, size = large, false;
  }
};

/// The session's word to its desk that a piece has taken a step, so that what waits on it can be
/// answered. Said only by the session's conductor.
struct Stepped {
  std::string piece;
  std::int64_t step = 0;
  ZENGINE_SHAPE(Stepped, "living.Stepped", 1, ZEN_FIELDS(piece, step));
};

/// The mail's word to itself, said behind a letter's Kept and then behind each thing that brings:
/// the ask for the letter, the letter handed, and Taken. When it has come round for each, whoever
/// heard of letter `n` has said what came of it.
struct Settle {
  std::int64_t n = 0, rounds = 3; ///< `rounds` still to go
  ZENGINE_SHAPE(Settle, "living.mail.Settle", 1, ZEN_FIELDS(n, rounds));
};

/// The session's word to its desk that the person answered about `name` (a piece's or weave's
/// name, "core" or "seed"), so that the guests waiting on it can be told. Said only by the
/// session's conductor, and the desk takes it from no one else. It decides nothing: the decision
/// was made in the person's dialog and recorded before this is said.
struct Answered {
  std::string name;
  bool ok = false;
  std::string words;
  ZENGINE_SHAPE(Answered, "living.Answered", 1, ZEN_FIELDS(name, ok, words));
};

/// The session's word to its desk that who waits for what is new in an application is to have it (live.cpp).
struct LiveNews {
  std::string key;
  ZENGINE_SHAPE(LiveNews, "living.LiveNews", 1, ZEN_FIELDS(key));
};

/// The session's word to its warden: install anew what this one may say (speech.cpp).
struct Regrant {
  std::int64_t id = 0;
  ZENGINE_SHAPE(Regrant, "living.Regrant", 1, ZEN_FIELDS(id));
};

/// A load, reload or hand-over held until the person decides on its build (approvals.cpp).
struct Request {
  enum class Kind { Piece, Weave, Reload, Core };
  int id = 0;
  Kind kind = Kind::Piece;
  std::string name;     ///< the piece's or weave's name in the session; "core" for a hand-over
  std::string artifact; ///< the name its standing decision is kept under
  std::string owner;    ///< whose library it is: the guest whose "rebuilds" would cover it
  std::string asker;    ///< who asked this time
  std::string file, build, pinned, at;
  bool rebuild = false; ///< of one allowed before, as `pinned`
  bool boxed = false;   ///< `build` runs in Loom's box: told of the bytes that were judged, and not of what is at `file` since
  bool moved = false;   ///< a weave that was allowed at another role than it asks for now
  bool trusts = false;  ///< a person wants to let it out of its box
  std::string wants;    ///< of a newer version: what it says that it wants, and may not; empty when that is nothing
  std::string folder;   ///< boxed: where the files are that it is handed; empty when it is handed none
  bool was_boxed = false; ///< what runs under this name now does: a native build in its place can do far more
  msg::Load load;
  msg::LoadWeave weave;
  std::string reload_path;
  int question = 0;        ///< the question shown or queued, which `_asked` says the facts of; 0 when none is
};

/// What a question says it is about. Its answer is about this and nothing else, though what waits be gone or another
/// by then.
struct Asked {
  std::string artifact, name, build;
  bool boxed = false;
  std::string folder, role; ///< of a boxed piece, and of a weave
};

/// What is said of a request when it is asked about.
inline Asked shown(const Request& r) { return {r.artifact, r.name, r.build, r.boxed, r.folder, r.kind == Request::Kind::Weave ? r.weave.role : std::string()}; }

/// "Allow its rebuilds until": any build of `artifact` that `owner` loads, until then.
struct Rebuilds {
  std::string artifact, owner, until_text, note;
  std::int64_t until = 0; ///< seconds since 1970
  bool boxed = false;     ///< it was given to a boxed piece, and is for boxed builds of it alone
};

/// Where an application came from. A file's name was chosen by whoever made it, so it stands in signs that no such name has.
std::string origin(const apps::Version& v);

/// How often something loaded brought the session down lately, and with which build of its library.
struct Crashes {
  int n = 0;
  std::int64_t at = 0; ///< seconds since 1970, of the last
  std::string build;
};

inline double now_ms() { return double(SDL_GetTicksNS()) / 1e6; }

/// Where a window stands and how large it is, without its frame.
struct Stood {
  int x = 0, y = 0, w = 0, h = 0;
  bool operator==(const Stood&) const = default;
};

/// What `make --watch` says of one that is written just now (watched.cpp).
struct Making {
  bool quick = false; ///< what lies there is of `--watch`: it is not optimised, and is put there whole in one step
  std::string wrong;  ///< in the text that was saved last, which does not build
  std::string builds; ///< since when that text is being built, where it takes long
  fs::file_time_type stamp{};
};

/// What is done about what is kept by a name as another build comes (aside.cpp).
struct Aside {
  bool another = false;           ///< than the one that what is kept is of
  apps::Build was, is;
  std::optional<apps::Copy> copy; ///< what was kept, whole
  bool is_new = false;            ///< it was made for this
  bool was_here = false;          ///< the one that comes has run here before: what it knows nothing of is no news of it
  std::optional<apps::Copy> own;  ///< what the one that comes last kept itself, where it goes by something that what is kept now has nothing of
  std::string own_lacks;          ///< of what
  bool own_set = false;           ///< with what was set of it then: what is set now is another program's
};

/// One piece in the session.
struct Piece {
  std::string name, owner; ///< `owner`: whose library it runs, who loaded or last reloaded it from there
  fs::path file, assets_folder;
  fs::path running; ///< the copy that is loaded
  fs::file_time_type stamp{};
  std::uintmax_t size = 0;
  bool watch = false;
  Newer newer;
  Making making;
  loom::WeaveId id;
  std::unique_ptr<zen::Watch> files; ///< its assets folder, when it is watched
  std::unique_ptr<zen::Assets> assets;
  std::unique_ptr<zen::Screen> screen;
  SDL_WindowID window = 0; ///< the screen's, once it was shown (standing.cpp)
  std::string title;         ///< of its window, also while that was never shown
  Stood stood;             ///< when that was last looked at
  zen::Vector2 told_size;  ///< of the window, as it was last told
  bool out_of_sight() const; ///< it was put away, alone or with all others: it takes no step and is not drawn
  std::unique_ptr<zen::Shelf> shelf;
  std::unique_ptr<zen::Sounder> sounder;
  std::string since; ///< it is open; a restart of the session does not count
  std::int64_t step = 0;
  Pace pace;
  zen::ClockTeller clock; ///< what the clock on the wall says, and what of it the piece was told
  std::int64_t steps_taken = 0; ///< how many times it was told to move, however far each went
  /// Its text was changed a moment ago: the last one that it was seen to bear, and who changed it. It has that again when it falls.
  struct TextBefore {
    std::string text;
    loom::WeaveId asker;
    double since = 0;
    std::int64_t steps = 0;
  };
  std::optional<TextBefore> text_before;
  double text_noted = -1e9; ///< when it was last written down that somebody changes it
  double text_aside = -1e9; ///< and when what it keeps was last set aside for that
  double text_missed = -1e9; ///< and when it was last said that something went with its text
  std::deque<std::vector<zen::msg::InputEvent>> later; ///< what a guest did, one step's worth each
  bool paused = false, fresh = true;
  bool ended = false; ///< it asked to quit, and is installed: it is closed in the next turn
  std::string trouble;
  std::set<std::string> complained; ///< what went wrong, since its code and its files are as they are
  bool to_pick_up = false; ///< what it kept is given back once its Begin has been heard
  std::optional<Aside> aside; ///< it is another build than the one that kept what it was given: once it has taken that up it is looked at what is missing
  double aside_until = 0;
  std::string lacks;       ///< what it knows nothing of, and what brings that back (aside.cpp)
  double lacks_until = 0;  ///< until then that stands at the foot of its window
  std::string kept_at;     ///< when what it holds was last put down, or was found to be as it was
  std::string unkept;      ///< since then nothing of it is kept, why, and what one can do (unkept.cpp); empty: it is
  double unkept_whole = 0; ///< until then all of that stands at the foot of its window, and then one row
  double unkept_from = 0;  ///< since when it could not be put down; 0: it can
  bool closing_said = false; ///< that closing it now loses something
  std::size_t tried = 0;     ///< boxed: how large it was as it was last tried whether that comes back
  bool tried_well = true;    ///< and it does
  std::string tried_at;      ///< when it was last seen to, and set aside
  std::string gives, gives_words; ///< one that was set aside is to be given back to it in the next turn, and what is said then
  std::string lacks_said;  ///< the same as it was found when it was given what was kept, for whoever still waits for an answer
  Crashes crashes;
  bool boxed = false;     ///< it runs in Loom's box, and is handed its files, as it can read none
  bool stopped = false;   ///< it faulted there more often than the box takes, or held up the others: it moves no more until it is reloaded
  int faults = 0;         ///< boxed: how often the box made it anew after one
  int said = 0;           ///< boxed: how much it asked of the session since its last step
  double late = 0;        ///< boxed: how long the processor worked for it lately while the others waited, in milliseconds
  double waited = 0;      ///< boxed: how long they waited by the clock, beyond what a busy PC makes of that
  double share = 1;       ///< boxed: how much of the time its steps took the processor was at them; other programs have the rest
  int notes = 0;          ///< boxed: how many were written of it, since then
  double notes_from = -1e9;
  bool quits = false;     ///< it asked to end
  bool live = false;      ///< a person looks into it, and its window has the frame for that
  double live_until = 0;
  std::string live_colour; ///< the frame's, as that person's window has it
  double tried_until = 0; ///< native, and changed live: until then it is not put down, so that a fall by it is not kept
  struct Set { ///< what can be set of it (settings.cpp)
    std::string json;                       ///< its options.json, as it was read
    std::shared_ptr<const OptionList> list; ///< null: nothing can be
    std::optional<Options> yours;           ///< its person's file
    fs::file_time_type stamp{};
    std::map<std::string, std::string> waits; ///< changed by hand, and not written down yet
    std::map<std::string, std::string> meant; ///< by the text that it runs by, where that is another than the one among its files (texts.cpp)
    double waits_since = 0;
    bool lay = false;  ///< it is to be given what counts
    double lay_next = 0, lay_after = 0; ///< it said nothing of any yet, and is asked again then: less and less often
    std::string words; ///< what became of the file as this version came
    bool said = true;  ///< and it stands in the notes
    struct Own { ///< one that the application sets itself, as by a slider in its own window
      bool agreed = false; ///< it had what counts, since it was last given that
      std::string words;   ///< and has this now
      double since = 0;
    };
    std::map<std::string, Own> own;
    double own_next = 0, own_wrote = -1e9, own_until = 0; ///< until then it is looked at though it takes no step
    std::int64_t own_steps = -1;
  } set;
  std::string says;       ///< of WeaverOS, over its picture (settings.cpp)
  double says_until = 0;
};

/// One weave with no window, at a role of its own: a service the pieces ask.
struct Service {
  std::string name, role, owner;
  fs::path file, running;
  fs::file_time_type stamp{};
  std::uintmax_t size = 0;
  bool watch = false;
  Newer newer;
  loom::WeaveId id;
  Crashes crashes;
  bool boxed = false;
};

/// A piece or weave that is remembered and does not run: its library was not there, the session did not
/// take it, or it brought the session down. It stays in pieces.json until it is loaded or unloaded.
struct Absent {
  bool weave = false;
  std::string owner, why;
  msg::Load load;          ///< of a piece; of a weave, its name, path and watch
  std::string role;        ///< of a weave
  fs::file_time_type stamp{};
  std::uintmax_t size = 0; ///< of its library when it was last looked at; 0 when it was not there
  Newer newer;
  Crashes crashes;
};

class Session {
public:
  struct Options {
    fs::path home;          ///< where the session keeps everything
    bool headless = false;  ///< windows nobody sees, for a test
    bool sound = false;
    bool developer = false; ///< what a guest loads runs without asking the person
    /// The test seam (approvals.hpp): answers read from this file instead of a dialog. Honoured
    /// only headless, in a home no keeper keeps; empty in every other start.
    fs::path approvals_answers;
    unsigned root_least = 0; ///< for a test session alone, as above: the level root's door asks for
    double root_idle = 0;    ///< and the seconds root stays open without a line
    int listen = 7766;      ///< the door's port in a guests file this start writes
    double after = 0;       ///< end after this many seconds, for a test; 0 runs until told
    std::optional<zen::ClockSet> clock; ///< for a test: what the clock on the wall says to the pieces as it starts
    bool alone = false;     ///< bring nothing back: the keeper asks it when the session goes down again and again
    std::string stand_in;   ///< for a test session alone, as above: the server on this PC that stands for GitHub (core/places)
    double screen = 0;      ///< for a test session alone, as above: how many pictures a second a screen shows that stands in for one; 0 is none
    int cut_at = 0;         ///< for a test session alone, as above: end before this change to what is installed, as the power would
  };

  /// What `run` returns when it was asked to give way to a new core (`next_core`).
  static constexpr int handing_over = 75;

  explicit Session(Options options);
  ~Session();
  /// Run until quit. What to exit with.
  int run();

  // ---- for the session's own participants, inside a delivery ----

  Piece* piece_of(loom::WeaveId id);
  bool may_close_itself(const std::string& name) const; ///< it is installed, so `launch` finds it again
  // For what a boxed piece asks of the session (boxed.cpp):
  bool may_note(Piece& p);                             ///< whether it has written little enough lately to write again
  Piece* heard(loom::WeaveId id);                      ///< the piece that asks for something, or null when it asks for too much
  void refused(Piece& p, const std::string& what);     ///< said in the log, now and then; nothing for no words
  /// What went wrong as something was done for it, in its name and once: a sound that is not there. Nothing for no words.
  void complain(Piece& p, const std::string& words);
  /// What a piece misses of its files, and where that was looked for when the whole folder is not there: whoever loads it names it.
  std::string with_its_folder(const Piece& p, const std::string& words) const;
  Piece* piece_named(const std::string& name);
  bool was_put_away(const std::string& name) const { return _windows_away.contains(name); } ///< its window, by its person
  /// Why nothing can be done to a piece of this name, in words: what it is, or who is here.
  std::string no_piece(const std::string& name) const;
  /// Write it down: in the session's log, and, when `heard`, in the notes a guest reads.
  void note(const std::string& piece, std::string words, bool trouble, bool heard = true);
  std::string who(loom::WeaveId sender) const;

  /// Load, reload or take out a piece. The words say what happened; false when it did not.
  bool load(const msg::Load& m, const std::string& owner, loom::Mail* mail, std::string* words);
  bool reload(const std::string& name, const std::string& path, loom::Mail* mail,
              std::string* words, const std::string& asker = {});
  bool unload(const std::string& name, std::string* words);
  /// Load, reload or take out a weave with no window.
  bool load_weave(const msg::LoadWeave& m, const std::string& owner, std::string* words);
  bool reload_weave(Service& w, const std::string& path, std::string* words,
                    const std::string& asker = {});
  bool unload_weave(const std::string& name, std::string* words);
  Service* weave_named(const std::string& name);
  /// Whether `name` is here now: a guest connected, or a piece or weave loaded.
  bool here(const std::string& name) const;
  /// The guests that are connected now: each connection, and whose it is.
  std::vector<std::pair<loom::WeaveId, std::string>> connected() const;
  bool is_person(const std::string& name) const { return _guests.contains(name) && _guests.at(name).person; }
  /// Whether `name` reads mail here: a guest the guests file names, or one here now.
  bool reads(const std::string& name) const { return !called(name).empty(); }
  /// How whoever is meant by `name` is called here, whose name may differ in capitals from it: a guest, a piece, a weave,
  /// or `all`. Empty when that is nobody.
  std::string called(const std::string& name) const;
  /// `to` as a letter to them is kept, with those who are nobody here in `nobody`. The guests file is read again before,
  /// as somebody may have been let in since.
  std::string addressed(const std::string& to, std::vector<std::string>* nobody);
  /// The step at which what was put in reaches the piece.
  std::int64_t give(Piece& p, const std::vector<std::string>& doing, std::string* trouble);
  bool picture(Piece& p, msg::Pictured* out, std::string* trouble);
  msg::Status status() const;
  msg::Windows windows() const;
  msg::Notes notes_since(const std::string& piece, std::int64_t since) const;
  int keep_all(bool by_the_clock = false);
  void drive(Piece& p, const std::string& what);
  void quit() { _quit = true; }

  // ---- approvals (approvals.cpp): with developer mode off, the person decides what runs ----
  loom::WeaveId conductor_id() const { return _conductor_id; }
  /// The requests waiting and the decisions kept, in lines.
  std::string approvals_list() const;
  /// Ask the person to allow everything running now; false, with why, when it cannot be asked.
  bool ask_seed(const std::string& asker, std::string* words);
  /// Whether the person's answer about `name` is still to come.
  bool awaiting(const std::string& name) const;
  /// What is decided about `name`, in words.
  std::string decision_of(const std::string& name) const;
  /// Whether a hand-over to `core` may go ahead now; when not, it is held, or denied, as `words`
  /// say.
  /// Whether the core at `core` may take over: allowed by the person, or developer mode. Then `kept`
  /// is the session's own copy of just those bytes, which is what the launcher is given.
  bool may_hand_over(const fs::path& core, const std::string& asker, fs::path* kept, std::string* words);

  // ---- the logs (logs.cpp), and what a person holds (holds.cpp) ----
  /// The log `of` names, when the sender may read it, or write in it; else null, and why. Also the
  /// sender's kind and name.
  log::Book* log_for(loom::WeaveId sender, const std::string& of, bool write, std::string* kind, std::string* by, std::string* words);
  /// How the sender stands, as the guests file says it now.
  who::Standing standing(loom::WeaveId sender);
  /// Why this is not the sender's to say, by the first row of core/who that is about it; or nothing.
  template <class M> std::string turned_away(const M& m, loom::WeaveId sender) {
    const who::Standing by = standing(sender);
    for (const who::Row& r : who::rows) {
      if (r.word != M::zen_name || r.asked != who::Asked::first || who::is(r.who, by)) continue;
      if (const auto named = what_it_is_about(r.when, m)) return keep_turned_away(r.rule, sender), who::no(r.rule, *named);
    }
    return {};
  }
  /// What of it is written down.
  void keep_turned_away(who::Rule rule, loom::WeaveId sender);
  /// Whether the core that runs is this one, by its build.
  bool runs_core(const fs::path& core) const;
  /// A path that is not on a disk here, which only a person names, is looked for on a thread of its own, as another PC may
  /// take long to answer or never do. `then` is done in the session's turn once it is there, and says what came of it. The
  /// name under which the desk hears of that (`Answered`).
  std::string look_first(std::string library, std::string folder, std::function<bool(std::string*)> then);
  /// The same for anything that takes its time: `look` on a thread of its own, and `then` in the session's turn.
  std::string look_apart(std::function<void(std::stop_token)> look, std::function<bool(std::string*)> then);
  /// What an open application keeps, and a change of it (live.cpp). A change is done between two turns of the bus, and
  /// `live_soon` says what its answer waits for.
  msg::LiveFields look_live(const msg::LookLive& m, bool person);
  msg::Settings look_settings(const msg::LookSettings& m, bool person);
  void give_settings(const msg::GiveSettings& m, std::string* said, bool* ok);
  void lay_given(const msg::LaySettings& m, const std::string& by, loom::WeaveId asker, std::string* said, bool* ok);
  std::string live_soon(std::function<void(std::string* said, bool* ok)> does);
  std::string live_waits(const msg::LookLive& m, bool person);
  void live_waits_no_more(const std::string& key);
  // An application that is a text (texts.cpp).
  msg::Text look_text(const std::string& name);
  void change_text(const msg::ChangeText& m, const std::string& by, loom::WeaveId asker, std::string* said, bool* ok);
  bool keep_text(const std::string& name, const std::string& by, const who::Standing& as, std::string* key, std::string* words);
  void change_live(const msg::ChangeLive& m, const std::string& by, loom::WeaveId asker, std::string* said, bool* ok);
  void end_live(const msg::EndLive& m, const std::string& by, std::string* said, bool* ok);
  /// The folder of an application goes elsewhere (move.cpp). What its answer waits for, or nothing and why.
  std::string ask_move(const msg::Move& m, const std::string& who, const who::Standing& as, std::string* words);
  bool hold_back(const std::string& name, const std::string& by, const std::string& why, std::string* words);
  /// The hold this name is under, or null.
  const HeldBack* held_back(const std::string& name) const;
  /// The guest that is meant by `name`: names that differ in capitals alone are one.
  std::map<std::string, Guest>::const_iterator guest_named(const std::string& name) const;
  std::string guest_names() const; ///< all of them, for whoever named one that is none
  /// One of this name, or everyone who is here.
  msg::Someones who_is(const std::string& name);

  // ---- what each may say (speech.cpp) ----
  /// What this piece, weave, stand-in or guest may say now, but for what a guest may from the start.
  loom::LiveAuthority speech_of(loom::WeaveId id) const;
  loom::GrantAuthority administers(loom::WeaveId id);
  /// What came of installing it.
  void granted(loom::WeaveId id, const loom::GrantChange& change);
  /// In words: the rules the bus goes by, since when and why.
  std::string may_say(loom::WeaveId id) const;

  // ---- root (root.cpp), and what is decided there (decide.cpp) ----
  bool open_root(const std::string& by, msg::RootOpens* out, std::string* words);
  /// Where there is no root, the person is asked in the dialog whether a hold or a denial is lifted.
  bool ask_lift(const std::string& by, const std::string& name, std::string* words);
  void lift_answered(int question, bool yes);
  /// Whether programs' presses in the dialog are taken, said by a guest (living.Presses). False: `words` say why not.
  bool presses(const std::string& by, const std::string& how, std::string* words);
  void take_presses(bool yes, const std::string& by, std::string* words);
  /// What root's line would do, in words; false when it can do nothing, and then why, and what would.
  bool root_would(RootLine::What what, const std::string& name, const std::string& rule, std::string* does, std::string* right) const;
  bool root_does(RootLine::What what, const std::string& name, const std::string& rule, const std::string& by, std::string* words);
  log::Book& root_log();
  loom::Switchboard& bus() { return _bus; }
  std::string where() const; ///< the home, in words
  /// Whoever goes by this name on the bus, or stands at this role.
  loom::WeaveId named(const std::string& name) const;
  std::string who_at(loom::WeaveId id) const; ///< `who`, and for a part of the session its role

  // ---- what is installed (apps.cpp) ----
  /// Unpack this .zip, on a thread of its own, and put in what is in it: what came of it is said under `key`, as an
  /// Answered. `as`: how who asks stands. False, and why, when it is not begun.
  bool take(const std::string& zip, const std::string& by, const who::Standing& as, std::string* key, std::string* words);
  bool launch(const std::string& name, const std::string& by, std::string* words);
  /// Out of its box, by its person's word, or back into it (trust.cpp).
  bool trust(const std::string& name, bool back, const std::string& by, std::string* words);
  bool is_out_of_its_box(const std::string& name) const; ///< by its person's word, and its box is there still
  bool go_back(const std::string& name, bool as_it_was, const std::string& by, std::string* words);
  bool drop(const std::string& name, bool keep, bool delete_kept, std::string* words);
  msg::Apps look_apps(const std::string& name);
  /// Fetch what a list calls so, or what lies at this address, and put it in as `take` does (get.cpp).
  bool get(const std::string& asked, const std::string& by, const who::Standing& as, loom::WeaveId asker, std::string* key, std::string* words);
  /// Ask of all that was fetched whether there is a newer one. What comes of it is words, under `key`, and nothing else.
  bool look_for_newer(const std::string& by, const who::Standing& as, std::string* key, std::string* words);
  /// Whether this is what is installed under that name, but with other files beside it, and nobody would be asked.
  bool has_other_files(const msg::Load& m) const;
  /// What is called so here, as it is written: names that differ in case alone are one.
  std::string as_written(const std::string& name) const;

  // ---- what is set aside as another build comes (aside.cpp) ----
  apps::Copies copies_of(const std::string& name) const;
  static std::string id_of(const fs::path& library, const fs::path& assets); ///< which build that is, and with one that is a text which text
  apps::Build build_of(const std::string& name, const fs::path& file, const fs::path& running, const fs::path& assets) const;
  apps::Build build_of(const apps::App& a, const apps::Version& v) const;
  apps::Build kept_by(const std::string& name) const;
  /// What it holds is on the disk as it is now, so that a copy of that is one of now. True as well for one that cannot say it any more, as after a
  /// fall: there is no newer one of it then. False, and why, when it could not be written.
  bool is_down(loom::WeaveId id, const std::string& name, std::string* why);
  bool is_down(const Piece& p, std::string* why);
  /// Before this build is given what is kept by that name. False, and why, when it is not to have it, as that could not be set aside.
  bool sets_aside(const std::string& name, const apps::Build& is, const fs::path& assets, Aside* out, std::string* why);
  /// What was set of it has a guard of its own (heal_settings), and says nothing about what a version remembers: it is left out of what is held against another.
  std::optional<zen::Kept> remembered(const std::string& name, std::optional<zen::Kept> all, const fs::path& assets);
  void not_after_all(const std::string& name, const Aside& aside); ///< the build that came is not there
  void has_taken_over(const std::string& name, const Aside& aside);
  void thin_copies(const std::string& name, const std::string& build); ///< `build`: what runs now
  static std::string with_its_own(const Aside& aside);
  std::string begins_unset(Piece& p, const Aside& aside); ///< it is another program than the one before: what is said of that, where something was set of that one
  bool opens_with(const std::string& name, const std::string& copy, bool settings, std::string* words); ///< `settings`: what was set is as it was, too
  bool has_as_it_was(const std::string& name, std::string* words);
  /// What of the copy has no place in it, in words for whoever asked for it to run; nothing where all has one, or it has not begun yet.
  std::string look_what_is_missing(Piece& p);
  std::string lacks_words(const std::string& name) const; ///< for `apps`
  std::string aside_words(const std::string& name) const;
  void aside_turn();
  std::vector<zen::Mark> lacks_mark(const Piece& p) const;
  std::vector<zen::Mark> at_the_foot(const Piece& p, const std::string& head, const std::string& words) const;

  // ---- what it holds and cannot be kept (unkept.cpp) ----
  void see_unkept(Piece& p, const living::Held::PutDown& done);
  void say_at_next_start(const Piece& p, const std::string& words);
  void say_what_was_not_kept(Piece& p);
  void tell_its_person(Piece& p, const std::string& words);
  void could_not_take_up(Piece& p, const living::Held::PickUp& got);
  bool would_come_back(Piece& p, std::size_t bytes);
  void unkept_turn();
  bool may_close(const std::string& name, std::string* words); ///< false: it would lose something, and that is said once
  std::vector<zen::Mark> unkept_mark(const Piece& p) const;

  // ---- the storage broker (store.cpp) ----
  /// Whose space a sender's asks reach: its kind (pieces, weaves, guests) and name, and how its
  /// writes are signed. False for a sender the session does not know.
  bool space_of(loom::WeaveId sender, std::string* kind, std::string* name, std::string* writer);
  const store::Spaces& spaces() const { return _spaces; }
  mail::PostOffice& post_office() { return _post; }

  // ---- what it does for its weaves (stand_ins.cpp) ----
  /// Tell a weave that its code begins under this session, its stand-ins gone until it asks again.
  void weave_begins(const Service& w);
  /// Each turn: time gone by, published about ten times a second.
  void beat(double seconds);
  /// Put one weave's state down now.
  void keep_weave(loom::WeaveId id);
  /// A stand-in for `weave`, or its own one there made again; false, with why, when it cannot be.
  bool stand(loom::WeaveId weave, const weaves::Stand& m, std::string* words);
  /// The weave's stand-in at `as` goes, or every one it has when `as` is empty.
  void leave(loom::WeaveId weave, const std::string& as);
  /// The role `id` stands at, when it is a stand-in of `weave`'s; else empty.
  std::string stand_in_at(loom::WeaveId weave, loom::WeaveId id) const;
  /// Whether a weave may be put at `role`: no one holds it, and it is not a piece's.
  bool role_free(const std::string& role) const;

  /// Frees the lock when its time has run out, or when it was taken while connected and no
  /// connection of its holder's has been seen for 15 s (turns.cpp).
  void lock_turn(double seconds);
  turns::Lock lock_take(const std::string& who, const turns::Take& m);
  turns::Lock lock_give(const std::string& who, std::int64_t tag);
  turns::Lock lock_look(std::int64_t tag);
  /// Ask that the session end its turn and give way to the core at `core`.
  void hand_over_to(fs::path core) { _next_core = std::move(core), _quit = true; }
  const fs::path& next_core() const { return _next_core; }

private:
  void begin(Piece& p, loom::Mail* mail);
  bool begins(loom::WeaveId id) const; ///< whether it was built with this session's Zengine, and so can hear that it may
  // What the session does for a boxed piece is done outside of the box (boxed.cpp).
  static std::string no_boxed_one(const fs::path& file); ///< why this boxed file cannot be opened here; nothing for any other
  void hold_to_box(Piece& p, const fs::path& running); ///< whether it is boxed, and what is done for it accordingly
  /// What stands over a boxed piece's picture, where its window may have no title to say so.
  std::vector<zen::Mark> mark_of(const Piece& p) const;
  void held_up(Piece& p, const Worked& by, double most_by_clock); ///< by what it did in one turn, or by one picture of it
  void steps_boxed(loom::WeaveId id, int times);       ///< the steps that a turn has for it
  void fits_anew(loom::WeaveId id);              ///< its window may have another size
  void stop(Piece& p, const std::string& why, const std::string& note);
  void hand_files(Piece& p); ///< to one in the box
  /// The folder whose files a boxed piece may be handed, and have drawn and played, as it really is now; empty for none.
  std::string folder_for(Piece& p);
  /// Its pictures, sounds and fonts are read again when they are next asked for: by the session, which draws and plays
  /// them, and with `tell_files` by the piece, which lays itself out by them.
  void forget_files(Piece& p);
  void tell_files(Piece& p);
  void look_for_new_files();
  void complain_as_drawn(Piece& p); ///< of a picture, a font or a shader that could not be used for its window
  bool broke_down(const Piece& p); ///< whether the game stands still with what it threw, until new code or `again`
  /// The folder that `folder` is, whatever leads there; empty when there is none.
  static std::string real_folder(const fs::path& folder);
  /// Whether this boxed piece may be handed what is in there: its own, which is `assets` beside its library, or the
  /// one the person said yes to. Whoever loads a piece names its folder, and can name any.
  bool folder_allowed(const std::string& artifact, const std::string& folder, const fs::path& library) const;
  void asking_for(const std::string& owner, const fs::path& copy, const fs::path& library, const fs::path& folder); ///< what the policy is asked about next
  void tell_traps();         ///< which of them stopped on a fault, and go on
  /// Boxed: the code that runs once more, with what it kept and none of its faults counted. Where it falls over that as well, it has
  /// `instead`, or else begins as if nothing had been kept.
  bool made_anew(Piece& p, const zen::Kept* instead = nullptr);
  /// Code put behind a weave in place, by which it is given what the one before kept. It may fall over that, and nothing else goes
  /// with it: then it is there as one that was only just made, and `fell` has what was kept.
  struct Renewed {
    loom::ReloadResult is;
    std::optional<std::string> fell;
  };
  Renewed renew(const std::string& name, const fs::path& library);
  std::string set_aside(const std::string& name, const std::string& kept); ///< what it fell over; said, with the file that has it now
  void step(Piece& p, int times);
  fs::path copy_of(const std::string& name, const fs::path& file);
  bool put_down(Piece& p);
  void pick_up_waiting();
  bool remember_pieces(); ///< false when it could not be written, which is noted
  void bring_back_pieces();
  /// Why nothing may be called `name` here, or empty: it is taken, or a guest's. Names that differ in
  /// case alone are one: Windows makes no difference between them.
  std::string name_taken(const std::string& name) const;
  Absent* absent_named(const std::string& name);
  bool drop_absent(const std::string& name);
  /// Load one that does not run from where it is remembered to be.
  bool load_absent(const std::string& name, loom::Mail* mail, std::string* words);
  /// Which piece or weave brought the last session down, as the launcher wrote down; its name or empty.
  std::string brought_down(bool* weave);
  /// The person allowed a new build that could not be loaded: the one before it, which they had
  /// allowed too, is the one allowed again.
  void allow_again(const std::string& artifact, const fs::path& running, bool boxed);
  bool keep_core(const fs::path& core, const std::string& build, fs::path* kept, std::string* words);
  void look_for_new_code();
  void look_at_making(Piece& p);
  std::vector<zen::Mark> making_mark(const Piece& p) const; ///< over its picture, while the text that was saved last does not build
  double _made_lately = -1e12; ///< when somebody last saved something of an application that is watched
  void mount_participants(); ///< those who hear for it on the bus (desk.cpp)
  void open_door();
  /// The guests file, read. `again`: only when it is another than it was, and one that cannot be read
  /// then changes nothing.
  void read_guests(bool again);
  fs::path decisions_file() const;
  void read_decisions();
  bool write_decisions(std::string* words);
  std::string under_way(const std::string& name) const;
  void say_policy_notes();
  // What is installed (apps.cpp). The folder knows what is there, and `_pieces` what runs.
  void begin_apps();    ///< before anything is brought back: what was cut short is finished or undone
  void go_on_with_apps(); ///< after: what waited for the person asks again
  void close_ended();   ///< those that asked to quit, as by `close`
  void apps_turn();     ///< what was unpacked is put in; of what nobody allowed nothing is left
  bool put_in(apps::Unpacked u, const std::string& by, const who::Standing& as, std::string* words);
  bool bring_in(const std::string& name, const std::string& by, std::string* words); ///< its next version, in place of the one there is
  bool is_next(const std::string& name, const fs::path& file) const; ///< whether that is what this library is
  bool is_installed(const std::string& name, const fs::path& file) const;
  fs::path installed_library(const std::string& name, const fs::path& remembered) const; ///< which of its versions is to be loaded
  /// Its next version runs: from now on it is the one there is. `own`: it has what it last kept itself, and that in words.
  std::string came_in(const std::string& name, const std::string& own = {});
  std::optional<std::string> last_kept_by(const apps::App& a, const apps::Version& v) const;
  bool is_as_it_was(const std::string& name) const; ///< its person said what it is to have, and that is still to come
  void came_from(const std::string& name, const places::Release& r, bool followed); ///< `followed`: the account that it is from is called otherwise by now ///< what was put in by hand is what this release has
  void nothing_came(const std::string& name);        ///< of its next version
  void stop_asking(const std::string& name);         ///< the person: it is not wanted any more
  void was_opened(const std::string& name);
  std::string was_closed(const std::string& name);   ///< and what to say of it, or nothing when it is not installed
  bool said_no(const Request& r);                    ///< to a newer version of what is installed: that alone is refused
  bool is_weave(const std::string& name);            ///< and no application, though it does not run now
  bool has_another(const std::string& name) const;   ///< that goes on when its next version is refused
  std::string version_words(const Request& r) const; ///< for the person's question
  /// A reason to look twice at what is to be put in: as the whole question says it, and as its first look does.
  struct Careful {
    std::string whole, plain;
  };
  std::vector<Careful> careful_of(const std::string& name) const;
  /// Whether its newer version is from whom the one there is came from. By the address alone that cannot be said, as an address can be another's by
  /// now; and what is not known is no yes.
  static bool from_the_same_hands(const apps::App& a);
  /// Whether what is loaded now is a newer version that was fetched, and cannot be said to be from the same hands. Then it is asked about, also where its code
  /// is allowed already, until they said yes to that very .zip.
  bool comes_from_other_hands(const std::string& name) const;
  /// Whether their yes to the first was about this newer version of it, too: whoever brings it, whatever its code is.
  bool goes_with_the_first(const apps::App& a) const;
  /// An application that is a text has its code from the player of all of them, and that is allowed. What it is lies beside it, so a newer version is asked
  /// about as one with other code would be, until they said yes to that very .zip.
  bool is_asked_though_allowed(const std::string& name) const;
  /// Why that cannot be said, where it cannot; or nothing.
  static std::string hands_not_known(const apps::App& a);
  // What a friend reads first, and their no for now (first_look.cpp).
  FirstLook first_look(const Request& r) const; ///< none for what is shown whole at once
  void said_not_now(const Request& r, const std::string& hand);
  /// Whether the person said no when they asked for it themselves, so that nobody else can bring it up again.
  bool said_no_to(const std::string& artifact, const std::string& build, const std::string& owner, std::string* words) const;
  bool puts_back(apps::App& a, std::string* words);  ///< what it kept as it left this version
  bool finish_drop(const std::string& name, bool delete_kept, std::string* words);
  void forget_decision(const std::string& artifact); ///< but no denial
  msg::App look_at(const std::string& name);
  /// The store's policy, and what the session adds to it: a build under a "rebuilds until" is
  /// pinned before it is judged, an approved piece may say what its decision says, and a load
  /// refused for want of a decision is marked so that it is held (`_undecided`).
  loom::AdmissionPolicy approvals_policy();
  /// Records what is decided about a build. What stood for another until now is kept in mind for `allow_again`.
  bool put_for_build(const loom::host::AuthorityRule& next, std::string* why);
  /// Whether developer mode lets this in without asking the person; said when it does.
  bool let_in(const loom::AdmissionRequest& req);
  /// Hold a load the policy refused for want of a decision, and ask the person. Always false: the
  /// words say that it waits.
  bool hold(Request r, std::string* words);
  void ask_person(Request& r);
  std::string bus_words(const Request& r) const; ///< what it may say, once allowed
  /// Each turn: what the person answered is recorded, and what waited on it is tried again.
  void approvals_turn();
  /// Whether a person loads or makes this themselves, and the box holds it: about that nobody is asked. Not what was put in from a .zip, which
  /// somebody else made; and not what they denied.
  bool theirs_and_boxed(const loom::AdmissionRequest& req) const;
  /// Whether this is a newer version of an application that they allowed: from where the one before came from, or put in by their own hand; in the
  /// box as that was, and wanting to say no more than that may. The yes to the first was about the application, so nobody is asked again.
  bool allowed_with_the_first(const loom::AdmissionRequest& req) const;
  // ---- out of its box, and back into it (trust.cpp) ----
  /// Whether this file is what an application that is in its box brought along without one, by its bytes: nothing but `trust` runs that under its name.
  bool is_without_its_box(const std::string& name, const fs::path& file) const;
  /// What runs now is the other of the two that it brought.
  std::string is_the_other(const std::string& name);
  void stays_in_its_box(const Request& waits, const std::string& hand);
  FirstLook look_of_trust(const Request& r) const;
  std::string trust_words(const std::string& name) const;
  bool _trusting = false; ///< a reload is what `trust` wants
  /// It is so for as long as this is there, however the reload ends.
  struct Trusting {
    Trusting(bool* is, bool yes) : _is(is) { *_is = yes; }
    ~Trusting() { *_is = false; }
    Trusting(const Trusting&) = delete;
    Trusting& operator=(const Trusting&) = delete;

  private:
    bool* _is;
  };
  /// What a library says that it wants, and that this decision does not give it; empty when that is nothing.
  static std::string wants_more(const loom::CapabilityAsk& ask, const loom::host::AuthorityRule& than);
  /// A build that they allowed is remembered as that, so that going back to it asks nothing (approvals.json).
  void had_a_yes(const std::string& artifact, const std::string& build);
  void read_rebuilds();
  bool write_rebuilds(); ///< false when it could not be written, which is noted
  void end_rebuilds(const std::string& artifact); ///< whoever's: it is denied, and once that is lifted its next load asks
  /// The held request for `name` (a piece's or weave's name, or "core"), or none.
  Request* request_named(const std::string& name);
  bool drop_request(const std::string& name, Request::Kind kind);
  bool request_waits(const std::string& name) const;
  /// The person decided about what waits: recorded, and what waited is tried or refused. `how`: "by the
  /// person in the session's dialog at ...". `shown`: the build they were shown, and whether it is boxed.
  /// Both are copies: what waits is taken out as it is decided.
  bool decide(Request r, Choice choice, const std::string& how, Asked shown, std::string* words);
  void root_turn();
  std::string artifact_named(const std::string& name) const;
  /// What a build that is allowed for the first time may say: anything, but for what root made of it.
  /// One in the box may say what a window is made of, at its first and in developer mode too. Which it is, is told
  /// with its build, and is not looked up in a file that may be another by now.
  std::vector<std::string> first_speech(const std::string& artifact, bool boxed) const;
  std::vector<std::string> speech_for(const std::string& artifact, bool boxed) const;   ///< such a build, once it is allowed
  bool runs_boxed(const std::string& artifact) const; ///< whether what runs of it now does
  static std::vector<std::string> what_a_window_needs(); ///< what a boxed piece may say, until root gives it more
  void unmount(Piece& p);
  /// The name its standing decision is under: a piece's, a weave's, or for a stand-in its weave's.
  std::string artifact_of(loom::WeaveId id) const;
  void regrant(loom::WeaveId id);
  void regrant(const std::string& artifact); ///< whatever runs of it now, its stand-ins too
  void regrant_guests();                     ///< something was loaded, or went
  loom::Grant guests_grant() const;          ///< what a guest may say from the start
  void watch_refusals();
  /// Whether this was not refused in the last minute: one that goes on trying fills no log.
  bool first_in_a_while(const std::string& what);
  void say_refusals();
  template <class M>
  void tell(loom::WeaveId to, const M& m) {
    _bus.send(to, loom::Message(loom::to_value(m), _conductor_id));
  }
  void drain();

  Options _options;
  loom::Switchboard _bus;
  loom::host::AuthorityStore _store;
  std::unique_ptr<loom::Kernel> _kernel;
  loom::host::Reactor _wait;
  std::unique_ptr<loom::BridgeServer> _door;
  loom::WeaveId _conductor_id, _desk_id, _weaves_id, _warden_id;
  std::vector<std::unique_ptr<Piece>> _pieces;
  std::map<std::string, Stood> _windows_stood; ///< by a piece's name, also of those that are closed: windows.json
  std::set<std::string> _windows_away; ///< those that their person put away, also over a restart: until they are opened again, or closed
  bool _windows_anew = false;
  void look_for_windows(), look_no_more(), look_at_windows(), remember_windows();
  static bool SDLCALL comes_up(void* me, SDL_Event* e);
  std::unique_ptr<HeldByHand> _by_hand; ///< for as long as it runs
  void place(Piece& p);
  std::vector<std::unique_ptr<Service>> _weaves;
  std::vector<Absent> _absent;
  std::deque<msg::Note> _notes;
  std::int64_t _next_note = 1;
  std::size_t _policy_notes_said = 0;
  std::map<std::string, Guest> _guests; ///< by name, from the guests file
  std::string _guests_text;             ///< that file, as it was last read
  double _guests_looked = 0;            ///< when, by the process's clock
  double _began = now_ms();             ///< the same: this core
  double running_for() const { return (now_ms() - _began) / 1000; } ///< in seconds
  std::unique_ptr<log::Book> _log;      ///< the shared one, <home>/session.log
  std::map<std::string, std::unique_ptr<log::Book>> _own_logs; ///< by whose, <home>/private/
  std::vector<HeldBack> _held_back;
  std::map<std::string, std::string> _denied; ///< what the person denied, by artifact, and when
  std::map<std::string, loom::host::AuthorityRule> _stood; ///< the decision before the last, by artifact
  std::map<std::string, std::vector<std::string>> _speech; ///< what each may say, where root set it, by artifact
  std::unique_ptr<log::Book> _root_log;       ///< <home>/private/root.log
  std::unique_ptr<Wake> _root_wake;
  ToldToEnd _told;
  std::unique_ptr<DisplayGone> _display_gone;
  std::string _in_the_way; ///< why the dialog was last said not to be seen
  struct Seen {
    std::string by, at;
  };
  std::optional<Seen> _presses; ///< who has seen the warning about programs' presses, which are taken since; kept beside the home
  /// What a person asked to have lifted, where the dialog is what asks (decide.cpp), by its question.
  struct Lifting {
    std::string name, by, does;
  };
  std::map<int, Lifting> _liftings;
  std::unique_ptr<Root> _root;
  std::uint16_t _port = 0;
  std::string _started, _core_started, _core_build;
  int _copies = 0, _pictures = 0;
  bool _quit = false, _bringing_back = false;
  living::Held _held;
  apps::Folder _apps;
  static constexpr std::size_t most_taking = 4;
  /// A .zip that is being unpacked, and before that fetched when it has a `repo`; or only words that are fetched.
  struct Taking {
    std::string key, by, zip, repo;
    who::Standing as;
    bool only_looks = false, by_address = false, own_text = false; ///< `by_address`: which a person named, and no list
    apps::Unpacked got;
    std::optional<places::Release> release;
    bool is_newest = false; ///< it is here already, and there is no newer one
    std::string along;      ///< what is said before what came of it
    std::atomic<std::uint64_t> came = 0, of = 0;
    loom::WeaveId asker;    ///< is told how far it is, when it takes its time
    double tell_at = 0;     ///< the next time
    std::atomic<bool> done = false;
    std::jthread thread; ///< last: it ends before what it writes to goes
  };
  std::vector<std::unique_ptr<Taking>> _taking;
  struct Looking {
    std::string key, why; ///< `why` it is not there; written by the thread before `done`
    std::function<bool(std::string*)> then;
    std::atomic<bool> done = false;
    std::jthread thread;
  };
  std::vector<std::unique_ptr<Looking>> _looking;
  // What an application keeps, seen and changed while it runs (live.cpp).
  struct LiveChange {
    std::int64_t n = 0;
    std::string piece, path, by, at, state;
    zen::Kept was, now, before; ///< `before`: what the last of it changed, where it was changed several times
    std::string was_said, now_said, before_said; ///< with the name that a number had then
    double since = 0;
    loom::WeaveId asker{}; ///< who changed it, to be told when it does not stand; nobody once the session began anew
    std::int64_t steps = 0;
    bool tried = false; ///< it took some steps with it, and stands
    bool looked = true; ///< whether it still stands was looked at since the session began
  };
  struct LiveTried {
    std::string piece, path, to;
  };
  std::vector<LiveChange> _live;
  void does_not_stand(const LiveChange& c, const char* how); ///< it was said that it is so, and by now it is not
  LiveTried _live_tried;           ///< what a native one is trying now: should the session end by it, that is known afterwards
  std::vector<LiveTried> _live_fell; ///< what native ones brought the session down by
  std::vector<zen::Mark> live_mark(const Piece& p) const;
  std::vector<zen::Mark> signs_over(const Piece& p) const; ///< what WeaverOS says over its picture
  std::set<std::string> _may_fall; ///< native ones of which the person was told what that may come to
  bool fell_by_a_change(const std::string& piece);
  void ends_by_a_change(const Piece& p);
  void texts_turn();
  struct TextThatRuns {
    std::string text, whole;                ///< `whole`: its path in what the piece keeps
    std::optional<std::string> made_out_of; ///< as its player says it, for the file beside the text
  };
  std::optional<TextThatRuns> text_that_runs(const Piece& p) const;
  bool is_its_file(const Piece& p, const std::string& text) const;
  static apps::Build with_a_changed_text(const apps::Build& of, const std::string& text);
  apps::Build kept_now(const std::string& name);
  apps::Build build_with(const Piece& p, const std::string& text) const; ///< whose text is another than the one among its files
  void look_what_stands(const Piece& p);
  std::int64_t _live_n = 0, _live_asks = 0;
  std::vector<std::pair<std::string, std::function<void(std::string*, bool*)>>> _live_asked;
  std::optional<zen::Kept> kept_of(const Piece& p) const;
  struct LiveLook { ///< somebody waits for what is new in it
    std::string key;
    msg::LookLive m;
    bool person = false;
    double next = 0, until = 0;
    std::int64_t steps = 0, news = 0;
    bool told = false;
  };
  std::vector<LiveLook> _live_looks;
  std::int64_t _live_news = 0; ///< goes up with each change of the list
  bool end_one(std::int64_t n, bool keep, bool sure, const std::string& by, std::string* said);
  msg::LiveChanged change_as_said(const LiveChange& c, bool person) const;
  bool well(const Piece& p); ///< it neither fell in its box just now nor broke down
  bool told_and_well(loom::WeaveId id, const std::string& whole, const zen::Kept& value);
  bool has_again(loom::WeaveId id, zen::Kept all);
  void means_by_its_text(Piece& p);
  std::optional<std::string> settings_as_meant(const Piece& p) const; ///< its options.json, as the text that it runs by means it; nothing: as it is
  void back_to(loom::WeaveId id, const std::string& whole, const zen::Kept& was);
  bool alter(const std::string& name, const std::string& path, const std::string& words, const zen::Kept* exactly, bool sure, const std::string& by, LiveChange* done, std::string* said);
  void live_turn();
  bool falls_by_a_change();
  void write_live();
  void read_live();
  // What can be set of an application (settings.cpp).
  double _settings_looked = 0;
  std::string setting_of(const Piece& p, const std::string& path) const;
  fs::path settings_file(const std::string& piece) const;
  std::string setting_now(const Piece& p, const std::string& name) const;
  void say_limits(const Piece& p, zen::Kept& all) const;
  void read_settings(Piece& p);
  void read_yours(Piece& p);
  void heal_settings(Piece& p);
  void forget_set_changes(const std::string& name); ///< of those that are changed live, those of what can be set: they wait for nobody's yes any more
  bool lay_settings(Piece& p);
  void set_by_hand(Piece& p, const std::string& path, const zen::Kept& value);
  void write_settings(Piece& p);
  void own_settings(Piece& p, bool ends);
  bool open_settings(Piece& p, std::string* words); ///< the file, with a row for each
  living::Options with_waits(const Piece& p) const;
  bool waits_for_a_yes(const Piece& p, const std::string& name) const; ///< changed by hand, and neither kept nor taken back
  void settings_turn();
  void dropped_on(Piece& p, const std::string& path); ///< a file, on its window
  std::vector<zen::Mark> words_over(const Piece& p) const; ///< what became of that, for some seconds
  // The folder of an application goes elsewhere (move.cpp).
  struct Moving;
  struct Holder;
  static const std::vector<Holder>& holders();
  std::unique_ptr<Moving> plan_move(const std::string& name, const std::string& where, std::string* words);
  bool do_move(const Moving& m, const std::string& who, std::string* words);
  std::string tell_holders(const Moving& m, std::string* told, std::string* untold);
  void files_went(const fs::path& from, const fs::path& real, const fs::path& to);
  bool rows_went(const fs::path& from, const fs::path& to);
  void went_there(const Moving& m);
  void finish_move(); ///< one that the power cut short
  /// Before each change that has to be whole or not at all: a test ends the session here (`--cut-at`).
  void before_change() {
    if (_options.cut_at && --_options.cut_at == 0) std::_Exit(9);
  }
  struct Shown {
    std::string mark;
    double at = 0;
  };
  std::map<std::string, Shown> _moves_shown; ///< by guest: the plan that they saw last, and when
  bool _brought_back = false;                ///< until then pieces.json is what comes back, and not what runs
  int _next_looking = 1;
  void looked_turn();
  int _next_taking = 1;
  // What could be had (get.cpp).
  std::map<std::string, places::Release> _by_address; ///< by name, what was fetched from no list's place, until its answer: a list wants its title
  fs::path own_places() const; ///< the list that a person added to, or wrote
  places::List to_be_had() const;
  void add_place(const apps::App& a);
  void follow_place(const std::string& from, const std::string& to); ///< in the person's own list: the same page is there now ///< to the person's own list, now that it is in: what they said no to is not offered to them
  void tell_how_far(Taking& t);
  std::string is_here(const Taking& t) const; ///< fetched, and waiting for the person who asked for it
  std::string offered(std::vector<msg::Offer>* out) const; ///< what is not here, in rows
  std::string offer_words(const std::string& name) const;
  std::string _apps_trouble; ///< what could not be written down, said once
  double _apps_again = 0, _apps_wait = 0; ///< when that is tried again, and how long it waits after
  std::string _dropping; ///< not taken out whole yet; as the session begins, not to be brought back
  bool _dropped = false; ///< and it is out, whole
  std::unique_ptr<Asker> _asker;
  std::vector<Request> _requests;
  std::vector<Rebuilds> _rebuilds;
  int _next_request = 1, _next_question = 1;
  /// Set by the policy when a load it refused waits on a decision: which, and about what build.
  struct Undecided {
    std::string artifact, build, pinned;
    bool rebuild = false, boxed = false;
    std::string folder;
    bool moved = false; ///< it was allowed, and at another role
    std::string wants;  ///< a newer version: what it says that it wants, and may not
  };
  std::optional<Undecided> _undecided;
  /// What was decided before a newer version came in without a question, until that one is open and it is known what it wants.
  std::optional<loom::host::AuthorityRule> _unasked;
  std::string _asking_owner; ///< whose load the policy is asked about now
  std::string _asking_folder; ///< and which folder's files it would be handed, when it is boxed; empty for any other
  fs::path _asking_library;   ///< and where its library is, beside which its own are
  std::string _asking_role;   ///< and where a weave is to stand; empty for a piece, and for one that stands there
  std::map<std::string, std::string> _roles; ///< where the person let each weave stand, by artifact (approvals.json)
  std::map<std::string, std::string> _said_no; ///< what a person asked for and then did not want, by artifact, and of which build (approvals.json)
  std::map<std::string, std::string> _agreed; ///< the .zip that they said yes to last, by its sum, by artifact
  std::map<std::string, std::vector<std::string>> _had_a_yes; ///< the builds of each that they allowed, the last of them last, by artifact (approvals.json)
  std::map<std::string, std::string> _folders; ///< the one the person let each boxed piece be handed, by artifact (approvals.json)
  std::set<std::string> _let_in; ///< by developer mode, and not yet asked what they may say
  struct Seed {
    int question = 0;
    std::string asker;
    struct Row {
      std::string artifact, name, build;
      bool boxed = false;
      std::string folder, role;
    };
    std::vector<Row> rows; ///< what the person was shown, by its build
  };
  std::optional<Seed> _seed;
  std::map<int, Asked> _asked; ///< each question that is not answered yet
  fs::path _next_core;                 ///< set when a hand-over was asked
  store::Spaces _spaces;
  mail::PostOffice _post;
  /// A stand-in on the bus: its role, whose it is, and itself.
  struct StandInRow {
    std::string as;
    loom::WeaveId weave, id;
  };
  std::vector<StandInRow> _stand_ins;
  /// What the bus took of what each may say, by its number, and since when it is so.
  struct Granted {
    std::vector<std::string> rules;
    std::string since;
  };
  std::map<std::uint64_t, Granted> _granted;
  std::map<std::string, double> _refused; ///< what was refused whom, and when it was last written down
  std::vector<std::string> _to_note;
  std::vector<loom::WeaveId> _trapped; ///< a delivery of theirs did not end as it should
  std::set<std::uint64_t> _overtaken;  ///< those of them that the clock overtook, by no fault of their own
  double _beat_waited = 0; ///< seconds since the last beat was published
  double _lock_looked = 0;  ///< seconds since the lock was last looked at by its turn
  double _holder_unseen = 0; ///< seconds the lock's holder has had no connection, when it matters
};

} // namespace living
