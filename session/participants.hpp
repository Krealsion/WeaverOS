#pragma once

// What of the session itself stands on the bus and is spoken to: its store, its mail, its lock, its logs, and those who hear the pieces.
// The desk, where the guests come in, is in desk.hpp. Each is a weave, and what a weave is made of is much for a compiler to read:
// so they are read where they are made or do something, and not by everything that knows the session.

#include "session.hpp"

namespace living {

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

} // namespace living
