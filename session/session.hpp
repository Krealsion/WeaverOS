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
#include <places.hpp>
#include <held.hpp>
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

/// One piece in the session.
struct Piece {
  std::string name, owner; ///< `owner`: whose library it runs, who loaded or last reloaded it from there
  fs::path file, assets_folder;
  fs::path running; ///< the copy that is loaded
  fs::file_time_type stamp{};
  std::uintmax_t size = 0;
  bool watch = false;
  Newer newer;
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
  std::deque<std::vector<zen::msg::InputEvent>> later; ///< what a guest did, one step's worth each
  bool paused = false, fresh = true;
  bool ended = false; ///< it asked to quit, and is installed: it is closed in the next turn
  std::string trouble;
  std::set<std::string> complained; ///< what went wrong, since its code and its files are as they are
  bool to_pick_up = false; ///< what it kept is given back once its Begin has been heard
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

/// What the session does for its weaves, at `living.weaves` (stand_ins.cpp; weaves.hpp says the
/// shapes): stand-ins for one that speaks for others, and its state put down when it asks.
class Weaves : public loom::WeaveBase<
                   Weaves, zen::msg::Held,
                   loom::Accept<weaves::KeepMe, weaves::Stand, weaves::Leave>,
                   loom::Emit<weaves::Begins, weaves::Beat, weaves::Stood, weaves::Heard>> {
public:
  explicit Weaves(Session* s) : _s(s) {}
  void on(const weaves::KeepMe& m, loom::Mail& mail);
  void on(const weaves::Stand& m, loom::Mail& mail);
  void on(const weaves::Leave& m, loom::Mail& mail);

private:
  Session* _s;
};

using StoreHears = loom::Accept<store::Put, store::Get, store::Drop, store::Keys>;
static_assert(all_decided(StoreHears{}), "somebody has to decide in core/who whose each word is that is heard here");
/// The storage broker, at `living.store`: a private space for each piece, weave and guest, told by
/// who sends, kept under <home>/store (store.cpp; core/store says the shapes).
class Store : public loom::WeaveBase<Store, zen::msg::Held,
                                     StoreHears,
                                     loom::Emit<store::Kept, store::Got, store::KeyList>> {
public:
  explicit Store(Session* s) : _s(s) {}
  void on(const store::Put& m, loom::Mail& mail);
  void on(const store::Get& m, loom::Mail& mail);
  void on(const store::Drop& m, loom::Mail& mail);
  void on(const store::Keys& m, loom::Mail& mail);

private:
  Session* _s;
};

using MailHears = loom::Accept<mail::Post, mail::Take, mail::Unread, mail::Hand, mail::Taken,
    mail::Listen, mail::PostAlert, mail::LookAlerts, mail::SeeAlert, Settle>;
static_assert(all_decided(MailHears{}), "somebody has to decide in core/who whose each word is that is heard here");
/// The session's mail, at `living.mail` (mail.cpp; core/mail says the shapes and keeps the letters
/// under <home>/mail): letters between guests, pieces and weaves, told who wrote them by who sent.
class Mail : public loom::WeaveBase<
                 Mail, zen::msg::Held,
                 MailHears,
                 loom::Emit<mail::Posted, mail::Letters, mail::Kept, mail::Handed, mail::Listening, mail::Arrived, mail::Alerts, mail::AlertCame, mail::AlertSeen, Settle>> {
public:
  explicit Mail(Session* s) : _s(s) {}
  void on(const mail::Post& m, loom::Mail& mail);
  void on(const mail::PostAlert& m, loom::Mail& mail);
  void on(const mail::LookAlerts& m, loom::Mail& mail);
  void on(const mail::SeeAlert& m, loom::Mail& mail);
  void on(const mail::Take& m, loom::Mail& mail);
  void on(const mail::Unread& m, loom::Mail& mail);
  void on(const mail::Hand& m, loom::Mail& mail);
  void on(const mail::Taken& m, loom::Mail& mail);
  void on(const mail::Listen& m, loom::Mail& mail);
  void on(const Settle& m, loom::Mail& mail);

private:
  /// A letter kept, its writer not yet told: those who hear of it say first who they brought it to.
  struct Telling {
    std::int64_t tag = 0;
    bool alert = false;
    std::string from, to;
    std::vector<std::string> nobody; ///< the names in `to` that nobody has here
    std::vector<mail::Taken> taken;
    loom::DeferredAnswer answer; ///< a guest's; a piece or weave hears a reply, at `reply_to`
    loom::WeaveId reply_to;
    std::uint64_t correlation = 0;
  };
  void keep(const mail::Post& m, bool alert, loom::Mail& mail);
  /// To those of these names that want to hear of alerts.
  template <class M> void tell_of_alert(const std::vector<std::string>& names, const M& m, loom::Mail& mail);
  mail::Posted told(std::int64_t n, const Telling& t) const;
  Session* _s;
  std::map<std::int64_t, Telling> _telling; ///< by the letter's number
  std::map<std::uint64_t, bool> _listening; ///< by the connection that listens; whether that wakes its reader
  std::set<std::uint64_t> _hears_alerts;    ///< the connections that do
};

using TurnsHears = loom::Accept<turns::Take, turns::Give, turns::Look>;
static_assert(all_decided(TurnsHears{}), "somebody has to decide in core/who whose each word is that is heard here");
/// The one lock over the shared session, at `living.lock` (turns.cpp; living.hpp says the
/// shapes): held by the guest that took it, freed when its time runs out or its holder has gone.
class Turns : public loom::WeaveBase<Turns, zen::msg::Held,
                                     TurnsHears,
                                     loom::Emit<turns::Lock>> {
public:
  explicit Turns(Session* s) : _s(s) {}
  void on(const turns::Take& m, loom::Mail& mail);
  void on(const turns::Give& m, loom::Mail& mail);
  void on(const turns::Look& m, loom::Mail& mail);

private:
  Session* _s;
};

using LogsHears = loom::Accept<log::Look, log::Show, log::Write>;
static_assert(all_decided(LogsHears{}), "somebody has to decide in core/who whose each word is that is heard here");
/// The session's logs, at `living.log` (logs.cpp; core/log says the shapes, and who may read which).
class Logs : public loom::WeaveBase<Logs, zen::msg::Held, LogsHears, loom::Emit<log::Entries>> {
public:
  explicit Logs(Session* s) : _s(s) {}
  void on(const log::Look& m, loom::Mail& mail);
  void on(const log::Show& m, loom::Mail& mail);
  void on(const log::Write& m, loom::Mail& mail);

private:
  Session* _s;
};

/// Installs what each may say on the bus, which is done from inside a delivery (speech.cpp). It hears
/// the session alone, and decides nothing.
class Warden : public loom::WeaveBase<Warden, zen::msg::Held, loom::Accept<Regrant>, loom::Emit<>> {
public:
  explicit Warden(Session* s) : _s(s) {}
  void on(const Regrant& m, loom::Mail& mail);

private:
  Session* _s;
};

/// Hears what the pieces tell the one that keeps time, and tells them when to move.
class Conductor : public loom::WeaveBase<
                      Conductor, zen::msg::Held,
                      loom::Accept<zen::msg::Note, zen::msg::Quit, zen::msg::Drive>,
                      loom::Emit<zen::msg::Begin, zen::msg::Step, zen::msg::Recall, zen::msg::Closing,
                                 zen::msg::ShowBoxes, zen::msg::AssetsChanged, Stepped>> {
public:
  explicit Conductor(Session* s) : _s(s) {}
  void on(const zen::msg::Note& m, loom::Mail& mail);
  void on(const zen::msg::Quit& m, loom::Mail& mail);
  void on(const zen::msg::Drive& m, loom::Mail& mail);

private:
  Session* _s;
};

/// Takes each piece's pictures to its own window.
class Windows : public loom::WeaveBase<Windows, zen::msg::Held,
                                       loom::Accept<zen::msg::Picture, zen::msg::WindowWish, zen::msg::WindowWays, zen::msg::Copy>> {
public:
  explicit Windows(Session* s) : _s(s) {}
  void on(const zen::msg::Picture& m, loom::Mail& mail);
  void on(const zen::msg::WindowWish& m, loom::Mail& mail);
  void on(const zen::msg::WindowWays& m, loom::Mail& mail);
  void on(const zen::msg::Copy& m, loom::Mail& mail);

private:
  Session* _s;
};

/// Keeps each piece's saves in a folder of its own.
class Shelves : public loom::WeaveBase<Shelves, zen::msg::Held,
                                       loom::Accept<zen::msg::Save, zen::msg::DropSave, zen::msg::Remember>,
                                       loom::Emit<zen::msg::Note>> {
public:
  explicit Shelves(Session* s) : _s(s) {}
  void on(const zen::msg::Remember& m, loom::Mail& mail);
  void on(const zen::msg::Save& m, loom::Mail& mail);
  void on(const zen::msg::DropSave& m, loom::Mail& mail);

private:
  Session* _s;
};

/// Plays each piece's sounds, from its own files.
class Sounds : public loom::WeaveBase<Sounds, zen::msg::Held, loom::Accept<zen::msg::PlaySound, zen::msg::StopSound>> {
public:
  explicit Sounds(Session* s) : _s(s) {}
  void on(const zen::msg::PlaySound& m, loom::Mail& mail);
  void on(const zen::msg::StopSound& m, loom::Mail& mail);

private:
  Session* _s;
};

using DeskHears = loom::Accept<msg::Load, msg::Reload, msg::Unload, msg::LoadWeave, msg::UnloadWeave, msg::Do, msg::Drive, msg::TakePicture,
    msg::Read, msg::ReadNotes, msg::AskStatus, msg::Keep, msg::Shutdown,
    msg::HandOver, Stepped,
    msg::LookApprovals, msg::AskSeed, msg::AwaitApproval, Answered,
    msg::Who, msg::Hold, msg::Lift, msg::Presses, msg::OpenRoot,
    msg::Take, msg::Get, msg::Launch, msg::Back, msg::Drop, msg::LookApps, msg::Move, msg::LookLive, msg::ChangeLive, msg::EndLive, msg::LookWindows, LiveNews>;
static_assert(all_decided(DeskHears{}), "somebody has to decide in core/who whose each word is that is heard here");
/// The guests' door into the session: every ask a guest makes lands here.
class Desk : public loom::WeaveBase<
                 Desk, zen::msg::Held,
                 DeskHears,
                 loom::Emit<msg::Done, msg::Pictured, msg::Words, msg::Word, msg::Notes, msg::Note,
                            msg::Status, msg::PieceStatus, msg::Someones, msg::RootOpens, msg::Apps, msg::OnItsWay, msg::LiveFields, msg::LiveField, msg::LiveChanged, msg::Windows, msg::Window, loom::Result, loom::Refused, zen::msg::Begin,
                            zen::msg::Recall, zen::msg::Step, zen::msg::Drive>> {
public:
  explicit Desk(Session* s) : _s(s) {}
  /// All that is said to the desk: refused here to whom it is not for (gate.hpp), and otherwise done.
  template <class M> void on(const M& m, loom::Mail& mail);

private:
  void does(const msg::Load& m, loom::Mail& mail);
  void does(const msg::Reload& m, loom::Mail& mail);
  void does(const msg::Unload& m, loom::Mail& mail);
  void does(const msg::LoadWeave& m, loom::Mail& mail);
  void does(const msg::UnloadWeave& m, loom::Mail& mail);
  void does(const msg::Do& m, loom::Mail& mail);
  void does(const msg::Drive& m, loom::Mail& mail);
  void does(const msg::TakePicture& m, loom::Mail& mail);
  void does(const msg::Read& m, loom::Mail& mail);
  void does(const msg::ReadNotes& m, loom::Mail& mail);
  void does(const msg::AskStatus& m, loom::Mail& mail);
  void does(const msg::Keep& m, loom::Mail& mail);
  void does(const msg::Shutdown& m, loom::Mail& mail);
  void does(const msg::HandOver& m, loom::Mail& mail);
  void does(const Stepped& m, loom::Mail& mail);
  void does(const msg::LookApprovals& m, loom::Mail& mail);
  void does(const msg::AskSeed& m, loom::Mail& mail);
  void does(const msg::AwaitApproval& m, loom::Mail& mail);
  void does(const Answered& m, loom::Mail& mail);
  void does(const msg::Who& m, loom::Mail& mail);
  void does(const msg::Hold& m, loom::Mail& mail);
  void does(const msg::Lift& m, loom::Mail& mail);
  void does(const msg::Presses& m, loom::Mail& mail);
  void does(const msg::OpenRoot& m, loom::Mail& mail);
  void does(const msg::Take& m, loom::Mail& mail);
  void does(const msg::Get& m, loom::Mail& mail);
  void does(const msg::Launch& m, loom::Mail& mail);
  void does(const msg::Back& m, loom::Mail& mail);
  void does(const msg::Move& m, loom::Mail& mail);
  void does(const msg::LookLive& m, loom::Mail& mail);
  void does(const msg::ChangeLive& m, loom::Mail& mail);
  void does(const msg::EndLive& m, loom::Mail& mail);
  void does(const LiveNews& m, loom::Mail& mail);
  void does(const msg::LookWindows& m, loom::Mail& mail);
  void does(const msg::Drop& m, loom::Mail& mail);
  void does(const msg::LookApps& m, loom::Mail& mail);

  struct Waiting {
    std::string piece;
    std::int64_t step = 0;
    loom::DeferredAnswer answer;
  };
  Session* _s;
  std::vector<Waiting> _waiting;
  std::vector<std::pair<std::string, loom::DeferredAnswer>> _awaiting; ///< the person's answers
  struct LookWaits {
    std::string key;
    loom::WeaveId of;
    msg::LookLive m;
    bool person = false;
    loom::DeferredAnswer answer;
  };
  std::vector<LookWaits> _looking; ///< who waits for what is new in an application (live.cpp)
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
  std::string live_soon(std::function<void(std::string* said, bool* ok)> does);
  std::string live_waits(const msg::LookLive& m, bool person);
  void live_waits_no_more(const std::string& key);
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
  void keep_for_back(const std::string& name);       ///< a copy of what it has put down, before its next version, which is let in, has it
  std::string came_in(const std::string& name);      ///< its next version runs: from now on it is the one there is
  void came_from(const std::string& name, const places::Release& r); ///< what was put in by hand is what this release has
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
    bool only_looks = false, by_address = false; ///< `by_address`: which a person named, and no list
    apps::Unpacked got;
    std::optional<places::Release> release;
    bool is_newest = false; ///< it is here already, and there is no newer one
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
    zen::Kept was, now;
    std::string was_said, now_said; ///< with the name that a number had then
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
  void back_to(loom::WeaveId id, const std::string& whole, const zen::Kept& was);
  bool alter(const std::string& name, const std::string& path, const std::string& words, const zen::Kept* exactly, bool sure, const std::string& by, LiveChange* done, std::string* said);
  void live_turn();
  void write_live();
  void read_live();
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
  void add_place(const apps::App& a); ///< to the person's own list, now that it is in: what they said no to is not offered to them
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
  };
  std::optional<Undecided> _undecided;
  std::string _asking_owner; ///< whose load the policy is asked about now
  std::string _asking_folder; ///< and which folder's files it would be handed, when it is boxed; empty for any other
  fs::path _asking_library;   ///< and where its library is, beside which its own are
  std::string _asking_role;   ///< and where a weave is to stand; empty for a piece, and for one that stands there
  std::map<std::string, std::string> _roles; ///< where the person let each weave stand, by artifact (approvals.json)
  std::map<std::string, std::string> _said_no; ///< what a person asked for and then did not want, by artifact, and of which build (approvals.json)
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

template <class M> void Desk::on(const M& m, loom::Mail& mail) {
  static_assert(can_be_asked<M>(), "a row of core/who is about this word by a test that session/gate.hpp does not have for it");
  if constexpr (who::has_a_row(M::zen_name))
    if (std::string no = _s->turned_away(m, mail.sender()); !no.empty()) return (void)mail.answer(loom::Refused{std::move(no)});
  does(m, mail);
}

} // namespace living
