#pragma once

// The desk, where each ask of a guest lands. It is apart from session.hpp for the reason that participants.hpp gives.

#include "gate.hpp"
#include "session.hpp"

namespace living {

using DeskHears = loom::Accept<msg::Load, msg::Reload, msg::Unload, msg::LoadWeave, msg::UnloadWeave, msg::Do, msg::Drive, msg::TakePicture,
    msg::Read, msg::ReadNotes, msg::AskStatus, msg::Keep, msg::Shutdown,
    msg::HandOver, Stepped,
    msg::LookApprovals, msg::AskSeed, msg::AwaitApproval, Answered,
    msg::Who, msg::Hold, msg::Lift, msg::Presses, msg::OpenRoot,
    msg::Take, msg::Get, msg::Launch, msg::Back, msg::Trust, msg::Drop, msg::LookApps, msg::Move, msg::LookLive, msg::ChangeLive, msg::EndLive, msg::LookSettings, msg::GiveSettings, msg::LaySettings, msg::LookText, msg::ChangeText, msg::KeepText, msg::LookWindows, LiveNews>;
static_assert(all_decided(DeskHears{}), "somebody has to decide in core/who whose each word is that is heard here");
/// The guests' door into the session: every ask a guest makes lands here.
class Desk : public loom::WeaveBase<
                 Desk, zen::msg::Held,
                 DeskHears,
                 loom::Emit<msg::Done, msg::Pictured, msg::Words, msg::Word, msg::Notes, msg::Note,
                            msg::Status, msg::PieceStatus, msg::Someones, msg::RootOpens, msg::Apps, msg::OnItsWay, msg::LiveFields, msg::LiveField, msg::LiveChanged, msg::Settings, msg::Setting, msg::Text, msg::Windows, msg::Window, loom::Result, loom::Refused, zen::msg::Begin,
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
  void does(const msg::Trust& m, loom::Mail& mail);
  void does(const msg::Move& m, loom::Mail& mail);
  void does(const msg::LookLive& m, loom::Mail& mail);
  void does(const msg::ChangeLive& m, loom::Mail& mail);
  void does(const msg::EndLive& m, loom::Mail& mail);
  void does(const msg::LookText& m, loom::Mail& mail);
  void does(const msg::ChangeText& m, loom::Mail& mail);
  void does(const msg::KeepText& m, loom::Mail& mail);
  void does(const msg::LookSettings& m, loom::Mail& mail);
  void does(const msg::GiveSettings& m, loom::Mail& mail);
  void does(const msg::LaySettings& m, loom::Mail& mail);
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

template <class M> void Desk::on(const M& m, loom::Mail& mail) {
  static_assert(can_be_asked<M>(), "a row of core/who is about this word by a test that session/gate.hpp does not have for it");
  if constexpr (who::has_a_row(M::zen_name))
    if (std::string no = _s->turned_away(m, mail.sender()); !no.empty()) return (void)mail.answer(loom::Refused{std::move(no)});
  does(m, mail);
}

} // namespace living
