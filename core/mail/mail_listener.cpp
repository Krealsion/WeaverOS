// mail-listener: a weave that hears every Kept, asks for a letter when a guest tells it to, and says
// all it heard: what kit/checks/letters.py finds out with what a loaded weave can learn of the mail.

#include "mail.hpp"

#include <zen/kernel/export.hpp>
#include <zen/serialize.hpp>
#include <zen/weave/weave.hpp>

namespace {

struct Heard {
  std::vector<std::string> kept, handed; ///< each value as JSON, whatever is in it
  ZENGINE_SHAPE(Heard, "check.mail.Heard", 1, ZEN_FIELDS(kept, handed));
};
struct AskFor {
  std::int64_t n = 0;
  ZENGINE_SHAPE(AskFor, "check.mail.AskFor", 1, ZEN_FIELDS(n));
};
struct Say {
  ZENGINE_SHAPE(Say, "check.mail.Say", 1);
};

class MailListener final
    : public loom::WeaveBase<
          MailListener, Heard,
          loom::Accept<living::mail::Kept, living::mail::Handed, AskFor, Say>,
          loom::Emit<living::mail::Hand, Heard>> {
public:
  void on(const living::mail::Kept& m, loom::Mail&) { state_.kept.push_back(text(m)); }
  void on(const living::mail::Handed& m, loom::Mail&) { state_.handed.push_back(text(m)); }
  void on(const AskFor& m, loom::Mail& mail) {
    (void)mail.send_to_role(living::mail::role, living::mail::Hand{m.n});
  }
  void on(const Say&, loom::Mail& mail) { (void)mail.answer(state_); }

private:
  template <class T>
  static std::string text(const T& m) { return loom::compat::serialize(loom::to_value(m)); }
};

} // namespace

ZEN_EXPORT_WEAVE(MailListener)
