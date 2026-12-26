// What the session does for its weaves (weaves.hpp), at `living.weaves`: it tells each that its
// code begins, and that time goes by; puts one's state down when it asks; and keeps the stand-ins
// they ask for. A stand-in is a participant of the session's own bus that knows nothing but its
// shapes and its weave: what it hears goes to the weave as bytes, and what the weave tells it to
// say goes out as the stand-in's own word. The weave alone moves it.

#include "participants.hpp"
#include "session.hpp"

#include <algorithm>
#include <format>

namespace living {

namespace {

using Shapes = std::vector<std::shared_ptr<const loom::Schema>>;

bool same_shapes(const Shapes& a, const Shapes& b) {
  return std::ranges::equal(a, b, [](const auto& x, const auto& y) {
    return loom::same_identity(*x, *y);
  });
}

class StandIn final : public loom::Weave {
public:
  StandIn(Session* s, loom::WeaveId weave, std::string as, Shapes hears, Shapes says, bool answers)
      : _s(s), _weave(weave), _as(std::move(as)), _hears(std::move(hears)), _says(std::move(says)),
        _answers(answers) {}

  Shapes accepted_schemas() const override {
    Shapes all = _hears;
    all.push_back(loom::schema_of<weaves::Say>());
    all.push_back(loom::schema_of<weaves::Answer>());
    return all;
  }
  Shapes emitted_schemas() const override { return _says; }

  void handle(const loom::Message& in, loom::Bus& bus) override {
    const loom::Schema& shape = in.payload.schema();
    if (loom::same_identity(shape, *loom::schema_of<weaves::Say>())) {
      if (in.sender == _weave) say(loom::from_value<weaves::Say>(in.payload), bus);
      return;
    }
    if (loom::same_identity(shape, *loom::schema_of<weaves::Answer>())) {
      if (in.sender == _weave) answer(loom::from_value<weaves::Answer>(in.payload), bus);
      return;
    }
    weaves::Heard h;
    h.as = _as;
    h.from = std::int64_t(in.sender.value);
    h.from_role = in.provenance.authored_role();
    h.from_own = _s->stand_in_at(_weave, in.sender);
    h.correlation = std::int64_t(in.correlation);
    h.payload = weaves::value_bytes(in.payload);
    if (_answers) {
      if (loom::DeferredAnswer right = bus.make_deferred_answer(); right.valid()) {
        h.n = ++_heard;
        _waiting.emplace(h.n, std::move(right));
      }
    }
    (void)bus.role_send(_as, _weave, loom::Message(loom::to_value(h), {}));
  }

  loom::Value snapshot() const override { return loom::Value(state_shape()); }
  loom::Value policy() const override {
    loom::Value v(loom::lifecycle_policy_schema());
    v.set("max_reloads", loom::Cell::integer(0));
    v.set("revive_from_last_good", loom::Cell::boolean(true));
    return v;
  }
  void revive(const loom::Value&) override {}

  const Shapes& hears() const { return _hears; }
  const Shapes& says() const { return _says; }
  bool answers() const { return _answers; }

private:
  /// It keeps nothing: what it stands for is its weave's to keep.
  static std::shared_ptr<const loom::Schema> state_shape() {
    static const auto s = loom::make_schema("living.weaves.StandInState", 1, {});
    return s;
  }

  void say(const weaves::Say& m, loom::Bus& bus) {
    auto v = weaves::value_from(m.payload, _says);
    if (!v) return _s->note("", _as + ": told to say what is none of its shapes", true);
    loom::Message out(std::move(*v), {}, {}, std::uint64_t(m.correlation));
    const loom::WeaveId whom{std::uint64_t(m.whom)};
    if (m.as_role) {
      if (whom.valid()) (void)bus.role_send(_as, whom, std::move(out));
      else if (!m.to.empty()) (void)bus.role_send_to_role(_as, m.to, std::move(out));
      else (void)bus.role_publish(_as, std::move(out));
    } else {
      if (whom.valid()) (void)bus.send(whom, std::move(out));
      else if (!m.to.empty()) (void)bus.send_to_role(m.to, std::move(out));
      else (void)bus.publish(std::move(out));
    }
  }

  void answer(const weaves::Answer& m, loom::Bus& bus) {
    const auto found = _waiting.find(m.n);
    if (found == _waiting.end()) return;
    const loom::DeferredAnswer right = std::move(found->second);
    _waiting.erase(found);
    if (m.payload.empty()) return bus.release_deferred(right);
    if (auto v = weaves::value_from(m.payload, _says))
      return (void)bus.spend_deferred(right, loom::Message(std::move(*v), {}));
    _s->note("", _as + ": told to answer with what is none of its shapes", true);
    bus.release_deferred(right);
  }

  Session* _s;
  loom::WeaveId _weave;
  std::string _as;
  Shapes _hears, _says;
  bool _answers;
  std::int64_t _heard = 0;
  std::map<std::int64_t, loom::DeferredAnswer> _waiting;
};

} // namespace

void Weaves::on(const weaves::KeepMe&, loom::Mail& mail) { _s->keep_weave(mail.sender()); }

void Weaves::on(const weaves::Stand& m, loom::Mail& mail) {
  weaves::Stood out{m.as, false, ""};
  out.ok = _s->stand(mail.sender(), m, &out.words);
  (void)mail.as_role(weaves::role).send(mail.sender(), out);
}

void Weaves::on(const weaves::Leave& m, loom::Mail& mail) { _s->leave(mail.sender(), m.as); }

void Session::weave_begins(const Service& w) {
  leave(w.id, "");
  if (!_kernel->accepts(w.id, weaves::Begins::zen_name, weaves::Begins::zen_version)) return;
  const std::u8string home = _options.home.u8string();
  const weaves::Begins word{{home.begin(), home.end()}, w.name};
  (void)_bus.role_send_as(_weaves_id, weaves::role, w.id,
                          loom::Message(loom::to_value(word), _weaves_id));
}

void Session::beat(double seconds) {
  if ((_beat_waited += seconds) < 0.1) return;
  (void)_bus.role_publish_as(
      _weaves_id, weaves::role,
      loom::Message(loom::to_value(weaves::Beat{_beat_waited}), _weaves_id));
  _beat_waited = 0;
}

void Session::keep_weave(loom::WeaveId id) {
  for (const auto& w : _weaves) {
    if (w->id != id) continue;
    const Held::PutDown down = _held.put_down(_bus, w->id, w->name);
    if (down.was == Held::PutDown::Was::Failed) note(w->name, down.words, true);
  }
}

bool Session::stand(loom::WeaveId weave, const weaves::Stand& m, std::string* words) {
  if (std::ranges::none_of(_weaves, [&](const auto& w) { return w->id == weave; }))
    return *words = "a stand-in is for a weave this session loaded", false;
  Shapes hears, says;
  try {
    for (const loom::Bytes& b : m.hears) hears.push_back(weaves::shape_from(b));
    for (const loom::Bytes& b : m.says) says.push_back(weaves::shape_from(b));
  } catch (const std::exception& e) {
    return *words = e.what(), false;
  }
  for (const auto& [as, owner, id] : _stand_ins) {
    if (as != m.as || owner != weave) continue;
    const auto* was = dynamic_cast<const StandIn*>(_bus.weave(id));
    if (was && was->answers() == m.answers && same_shapes(was->hears(), hears) &&
        same_shapes(was->says(), says))
      return true;
  }
  if (m.as.empty()) return *words = "a stand-in wants a role", false;
  leave(weave, m.as);
  if (!role_free(m.as))
    return *words = "the role '" + m.as + "' is a piece's or held", false;
  try {
    // It may say what its weave may (speech.cpp), which is installed before the weave hears that it stands.
    const loom::WeaveId id = _bus.register_weave(
        std::make_unique<StandIn>(this, weave, m.as, std::move(hears), std::move(says), m.answers),
        loom::Grant{}, m.as);
    _stand_ins.push_back({m.as, weave, id});
    regrant(id), regrant_guests();
  } catch (const std::exception& e) {
    return *words = e.what(), false;
  }
  return true;
}

void Session::leave(loom::WeaveId weave, const std::string& as) {
  std::erase_if(_stand_ins, [&](const StandInRow& r) {
    if (r.weave != weave || (!as.empty() && r.as != as)) return false;
    (void)_bus.unregister_weave(r.id);
    _granted.erase(r.id.value);
    return true;
  });
}

std::string Session::stand_in_at(loom::WeaveId weave, loom::WeaveId id) const {
  for (const StandInRow& r : _stand_ins)
    if (r.weave == weave && r.id == id) return r.as;
  return {};
}

} // namespace living
