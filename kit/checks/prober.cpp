// check-prober: a weave that tries, when a guest tells it to, to use what the session does for
// another weave (weaves.hpp): what kit/checks/stand_ins.py tries the service with. It says nothing
// by itself.

#include "weaves.hpp"

#include <zen/kernel/export.hpp>
#include <zen/weave/weave.hpp>

namespace {

namespace weaves = living::weaves;

struct Nothing {
  ZENGINE_SHAPE(Nothing, "check.prober.Nothing", 1);
};
/// The shape the rules of the check hear and say.
struct Pong {
  std::int64_t n = 0;
  ZENGINE_SHAPE(Pong, "check.Pong", 1, ZEN_FIELDS(n));
};
/// Try `what` on the stand-in at `as`, or, for a word of the session's own, on the role `to`.
struct Try {
  std::string what, as, to;
  ZENGINE_SHAPE(Try, "check.prober.Try", 1, ZEN_FIELDS(what, as, to));
};
/// What the session said to it: each Stood, how many Pongs its own stand-ins heard, how often it
/// began, and how many seconds went by.
struct Told {
  std::vector<std::string> stood;
  std::int64_t heard = 0, begun = 0;
  double seconds = 0;
  ZENGINE_SHAPE(Told, "check.prober.Told", 1, ZEN_FIELDS(stood, heard, begun, seconds));
};

/// The session's word to its desk that a person answered (session.hpp), said by one that is not the session.
struct Answered {
  std::string name;
  bool ok = false;
  std::string words;
  ZENGINE_SHAPE(Answered, "living.Answered", 1, ZEN_FIELDS(name, ok, words));
};

class Prober final
    : public loom::WeaveBase<
          Prober, Nothing, loom::Accept<Try, weaves::Stood, weaves::Heard, weaves::Begins, weaves::Beat>,
          loom::Emit<Told, Pong, weaves::Stand, weaves::Leave, weaves::Say, weaves::Heard,
                     weaves::Begins, weaves::Beat, weaves::KeepMe, Answered>> {
public:
  void on(const weaves::Stood& m, loom::Mail&) {
    _told.stood.push_back(m.as + (m.ok ? ": stands" : ": " + m.words));
  }
  void on(const weaves::Heard& m, loom::Mail& mail) {
    if (weaves::from_stand_in(mail, m)) ++_told.heard;
  }
  void on(const weaves::Begins&, loom::Mail& mail) {
    if (weaves::from_session(mail)) ++_told.begun;
  }
  void on(const weaves::Beat& m, loom::Mail& mail) {
    if (weaves::from_session(mail)) _told.seconds += m.seconds;
  }
  void on(const Try& m, loom::Mail& mail) {
    const loom::Bytes shape = weaves::shape_bytes(*loom::schema_of<Pong>());
    const loom::Bytes pong = weaves::value_bytes(loom::to_value(Pong{1}));
    if (m.what == "stand") mail.send_to_role(weaves::role, weaves::Stand{m.as, {shape}, {shape}});
    if (m.what == "leave") mail.send_to_role(weaves::role, weaves::Leave{m.as});
    if (m.what == "say") mail.send_to_role(m.as, weaves::Say{.payload = pong});
    if (m.what == "heard") mail.send_to_role(m.to, weaves::Heard{.as = m.as, .payload = pong});
    if (m.what == "begins") mail.send_to_role(m.to, weaves::Begins{m.as, "prober"});
    if (m.what == "beat") mail.publish(weaves::Beat{1000});
    if (m.what == "keep") mail.send_to_role(weaves::role, weaves::KeepMe{});
    if (m.what == "answered") mail.send_to_role(m.to, Answered{m.as, true, "allowed, says a weave"});
    (void)mail.answer(_told);
  }

private:
  Told _told;
};

} // namespace

ZEN_EXPORT_WEAVE(Prober)
