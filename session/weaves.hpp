#pragma once

// What the session does for a weave with no window, besides loading it: it tells the weave when
// its time in this session begins and that time goes by, keeps its state when asked, and gives it
// places on the bus whose shapes are known only while it runs. A weave's own shapes are fixed when
// it is loaded; one that runs what a person writes (a rule, a flow) hears and says the shapes that
// were written, so it asks for a stand-in: a participant at a role of its own, hearing and saying
// the shapes it is given, that passes on what it hears and says what its weave has it say.
//
//     void on(const weaves::Begins& m, loom::Mail& mail) {
//       if (!weaves::from_session(mail)) return;
//       mail.send_to_role(weaves::role, weaves::Stand{"rule.heater", {shape_bytes(*hears)},
//                                                     {shape_bytes(*says)}});
//     }
//     void on(const weaves::Heard& m, loom::Mail& mail) {                       // what it heard
//       if (!weaves::from_stand_in(mail, m)) return; ...
//     }
//     mail.send_to_role("rule.heater", weaves::Say{.payload = value_bytes(v)});
//
// Begins and Beat are told to a weave that declares it hears them; Heard and Stood to the one that
// asked for the stand-in. Anyone on the bus can say a word of these shapes, so each of the
// session's is said as the role it is from, which no other can: `living.weaves`, or for Heard the
// role the stand-in stands at. A weave takes none that is not (`from_session`, `from_stand_in`).
//
// Who may ask: only a weave the session loaded, told by who sends and never by what it says. It
// asks for itself alone: KeepMe puts its own state down, Stand is refused at a role anyone holds,
// Leave ends its own stand-in, and a stand-in takes Say and Answer from its own weave.
//
// A stand-in lasts as long as its weave runs in this core: it goes when the weave is unloaded, and
// before each Begins, which is when a weave asks for those it needs.

#include <zen/kernel/schema_codec.hpp>
#include <zen/registry.hpp>
#include <zen/serialize.hpp>
#include <zen/weave/weave.hpp>
#include <zengine/messages.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace living::weaves {

inline constexpr const char* role = "living.weaves";

/// To a weave, each time its code begins under this session: loaded, brought back after a restart
/// (what it kept is given back first), or reloaded. `home` is
/// the session's folder.
struct Begins {
  std::string home;
  std::string name; ///< the weave's name in the session
  ZENGINE_SHAPE(Begins, "living.weaves.Begins", 1, ZEN_FIELDS(home, name));
};

/// Time going by: the seconds since the last beat, published from the session's own turn about ten
/// times a second.
struct Beat {
  double seconds = 0;
  ZENGINE_SHAPE(Beat, "living.weaves.Beat", 1, ZEN_FIELDS(seconds));
};

/// From a weave: put my state down now. The session puts every state down each 15 seconds and when
/// it ends; a weave whose state changed asks, so that a session killed loses nothing.
struct KeepMe {
  ZENGINE_SHAPE(KeepMe, "living.weaves.KeepMe", 1);
};

/// From a weave: a stand-in at the role `as`, hearing and saying these shapes (`shape_bytes`), or
/// the one it has there made again for them. `answers`: what it hears may be answered (`Answer`).
/// Answered by Stood.
struct Stand {
  std::string as;
  std::vector<loom::Bytes> hears, says;
  bool answers = false;
  ZENGINE_SHAPE(Stand, "living.weaves.Stand", 1, ZEN_FIELDS(as, hears, says, answers));
};

/// Whether the stand-in stands, and why not: the role is held, or the bus has one of its shapes
/// with other fields.
struct Stood {
  std::string as;
  bool ok = false;
  std::string words;
  ZENGINE_SHAPE(Stood, "living.weaves.Stood", 1, ZEN_FIELDS(as, ok, words));
};

/// From a weave: its stand-in at `as` goes.
struct Leave {
  std::string as;
  ZENGINE_SHAPE(Leave, "living.weaves.Leave", 1, ZEN_FIELDS(as));
};

/// From a stand-in to its weave: a message it heard, as `value_bytes`.
struct Heard {
  std::string as;            ///< the stand-in that heard it
  std::int64_t n = 0;        ///< to answer it by; 0 when it cannot be answered
  std::int64_t from = 0;     ///< who sent it, by its number on the bus
  std::string from_role;     ///< the role it was deliberately said as, if any
  std::string from_own;      ///< when a stand-in of the same weave said it, that one's role
  std::int64_t correlation = 0;
  loom::Bytes payload;
  ZENGINE_SHAPE(Heard, "living.weaves.Heard", 1,
                ZEN_FIELDS(as, n, from, from_role, from_own, correlation, payload));
};

/// From a weave to its own stand-in, at the stand-in's role: say this, to all who hear its shape,
/// or to the role `to`, or to the one participant `whom`. `as_role`: said deliberately as the role
/// it stands at.
struct Say {
  std::string to;
  std::int64_t whom = 0, correlation = 0;
  bool as_role = false;
  loom::Bytes payload;
  ZENGINE_SHAPE(Say, "living.weaves.Say", 1, ZEN_FIELDS(to, whom, correlation, as_role, payload));
};

/// From a weave to its own stand-in: the answer to what it heard as `n`, or, with no payload, that
/// there is none.
struct Answer {
  std::int64_t n = 0;
  loom::Bytes payload;
  ZENGINE_SHAPE(Answer, "living.weaves.Answer", 1, ZEN_FIELDS(n, payload));
};

/// Whether the session said the word being handled (Begins, Beat, Stood).
inline bool from_session(const loom::Mail& mail) { return mail.authored_from_role(role); }
/// Whether the stand-in it names said the Heard being handled.
inline bool from_stand_in(const loom::Mail& mail, const Heard& m) {
  return mail.authored_from_role(m.as);
}

inline loom::Bytes bytes_of(std::string_view s) { return {s.begin(), s.end()}; }
inline std::string_view view_of(const loom::Bytes& b) {
  return {reinterpret_cast<const char*>(b.data()), b.size()};
}

/// A shape, with those it nests, as bytes; and back. `shape_from` throws what is wrong.
inline loom::Bytes shape_bytes(const loom::Schema& s) {
  return bytes_of(loom::serialize(loom::encode_creation(s)));
}
inline std::shared_ptr<const loom::Schema> shape_from(const loom::Bytes& b) {
  const loom::Admission d = loom::admit(loom::parse(view_of(b)), loom::creation_schema());
  if (!d.ok()) throw std::invalid_argument("not a shape: " + d.first_error().message());
  loom::Registry nested;
  loom::decode_referenced(d.value(), nested);
  return loom::decode_schema(*d.value().get("shape")->as_message(), nested);
}

/// A value as bytes; and back, when it is one of `shapes`.
inline loom::Bytes value_bytes(const loom::Value& v) { return bytes_of(loom::serialize(v)); }
inline std::optional<loom::Value>
value_from(const loom::Bytes& b, const std::vector<std::shared_ptr<const loom::Schema>>& shapes) {
  const auto parsed = loom::parse(view_of(b));
  for (const auto& s : shapes) {
    if (parsed.claimed_name() != s->name() || parsed.claimed_version() != s->version()) continue;
    if (auto v = loom::admit(parsed, s)) return v.value();
  }
  return std::nullopt;
}

} // namespace living::weaves
