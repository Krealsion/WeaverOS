#include "link.hpp"
#include "signal.hpp"

#include "../session/system.hpp"

#include <zen/admission.hpp>
#include <zen/bridge/channel.hpp>
#include <zen/bridge/client.hpp>
#include <zen/kernel/schema_codec.hpp>
#include <zen/serialize.hpp>
#include <zengine/kept.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <format>
#include <fstream>
#include <iterator>
#include <mutex>
#include <set>
#include <thread>

namespace terminal {

namespace {
using Clock = std::chrono::steady_clock;
using ShapeName = std::pair<std::string, std::uint32_t>;

std::optional<zen::Kept> read_kept(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) return std::nullopt;
  return zen::Kept::from_text(std::string(std::istreambuf_iterator<char>(in), {}));
}

std::string text_at(const zen::Kept* map, const char* name) {
  const zen::Kept* v = map ? map->find(name) : nullptr;
  return v && v->as_text() ? *v->as_text() : std::string{};
}

/// A field of an answer, when it is a text.
std::string text_of(const loom::Value& v, const char* field) {
  const loom::Cell* c = v.get(field);
  return c && c->is(loom::Kind::Text) ? c->as_text() : std::string{};
}
} // namespace

struct Link::Impl {
  Setup setup;

  struct Out {
    std::uint64_t ask = 0;
    To to;
    std::string payload;
    bool answers = false; ///< an answer is waited for
  };
  struct Open {
    bool answers = false;
    Clock::time_point until;
  };

  mutable std::mutex m; // all below, up to the thread's own
  Standing standing;
  std::deque<Out> out;
  std::map<std::uint64_t, Open> open;
  std::uint64_t next = 0;
  std::deque<Arrival> in;
  std::size_t words_held = 0, lost = 0;
  std::unique_ptr<loom::Registry> shapes = std::make_unique<loom::Registry>();
  std::map<std::string, std::vector<std::uint32_t>> heard;
  std::set<ShapeName> wanted, asked, absent;
  bool stop = false;

  // The thread's own.
  std::unique_ptr<loom::BridgeClient> client;
  std::vector<loom::BridgeEvent> unread; ///< delivered in a shape that is not known yet
  std::vector<loom::Value> half_known;   ///< descriptions that name a shape not known yet
  std::string closed;                    ///< why the connection is over, once it is

  Signal poked;
  std::thread thread;

  explicit Impl(Setup s) : setup(std::move(s)) {
    standing.name = setup.name;
    standing.words = "not connected yet";
    thread = std::thread([this] { work(); });
  }
  ~Impl() {
    {
      std::lock_guard lock(m);
      stop = true;
    }
    poked.raise();
    thread.join();
  }

  /// Under the lock. An end of an ask is always kept; of plain words, the newest.
  void put(Arrival a) {
    if (a.kind == Arrival::Kind::Word) {
      if (words_held == setup.most_words) {
        in.erase(std::ranges::find(in, Arrival::Kind::Word, &Arrival::kind));
        ++lost, --words_held;
      }
      ++words_held;
    }
    in.push_back(std::move(a));
  }
  void end(std::uint64_t ask, Arrival::Kind kind, std::string words, std::optional<loom::Value> value = {},
           const loom::BridgeEvent* e = nullptr) {
    if (open.erase(ask) == 0) return; // it ended before
    put({kind, ask, std::move(value), std::move(words), e ? e->sender : 0, e ? e->authored_role : std::string{}});
  }

  std::uint64_t post(const To& to, const loom::Value& message, bool answers, double seconds) {
    std::uint64_t ask = 0;
    {
      std::lock_guard lock(m);
      ask = ++next;
      open[ask] = {answers, Clock::now() + std::chrono::milliseconds(std::int64_t(seconds * 1000))};
      // Nothing is kept for later: a line said to one session is not said to the next.
      if (!standing.connected) end(ask, Arrival::Kind::Refused, "not sent: " + standing.words);
      else out.push_back({ask, to, loom::serialize(message), answers});
    }
    poked.raise();
    if (setup.wake) setup.wake();
    return ask;
  }

  void work() {
    while (true) {
      {
        std::lock_guard lock(m);
        if (stop) return;
      }
      std::string why = connect();
      if (why.empty()) {
        talk();
        why = closed.empty() ? "the session closed its door" : closed;
        client.reset();
        unread.clear(), half_known.clear();
      }
      {
        std::lock_guard lock(m);
        standing.connected = false;
        standing.words = why;
        out.clear();
        while (!open.empty())
          end(open.begin()->first, Arrival::Kind::NotKnown, "the session went before it answered");
        shapes = std::make_unique<loom::Registry>(); // the next one may have others by the same names
        heard.clear(), wanted.clear(), asked.clear(), absent.clear();
        if (stop) return;
      }
      if (setup.wake) setup.wake();
      poked.wait({}, {}, 500);
    }
  }

  /// Come in by the session's door: nothing when it did, else why not.
  std::string connect() {
    const auto door = read_kept(setup.home / "door.json"), guests = read_kept(setup.home / "guests.json");
    const std::string listen = text_at(door ? &*door : nullptr, "listen");
    const std::size_t colon = listen.rfind(':');
    if (colon == std::string::npos) return "no session is up here";
    std::string credential;
    const zen::Kept* rows = guests ? guests->find("guests") : nullptr;
    if (rows && rows->list())
      for (const zen::Kept& row : *rows->list())
        if (text_at(&row, "name") == setup.name) credential = text_at(&row, "credential");
    if (credential.empty()) return "'" + setup.name + "' is no guest of this session yet";
    std::string error;
    if (!loom::bridge_net_init(&error)) return error;
    // The first thing that is said is the secret, before the door has shown whose it is; and any account may listen where
    // the session did, once it is down. So Linux is asked whose program is there: who listens, and then who took this.
    const auto port = std::uint16_t(std::atoi(listen.c_str() + colon + 1));
    const auto strangers = [&](const std::string& who) { return "a program of the account '" + who + "' listens where the session did, and nothing was said to it: it may be waiting for your secret"; };
    if (const std::string who = living::stranger_listens(port); !who.empty()) return strangers(who);
    const loom::socket_t socket = loom::bridge_connect_tcp(listen.substr(0, colon), port, &error);
    if (socket == loom::kInvalidSocket) return "no session is up here";
    const std::optional<std::string> took = stranger_took(std::int64_t(socket), port);
    if (!took || !took->empty()) return loom::bridge_close(socket), took ? strangers(*took) : std::string("the session's door did not answer");
    client = std::make_unique<loom::BridgeClient>(socket);
    if (!client->hello(setup.name, credential) || !client->await_admission(2500)) {
      const std::string why = client->denied() ? "the session did not let you in: " + client->denial()
                                               : std::string("the session's door did not answer");
      client.reset();
      return why;
    }
    std::lock_guard lock(m);
    standing.connected = true;
    standing.name = client->established_name();
    standing.words.clear();
    ++standing.session;
    closed.clear();
    return {};
  }

  void talk() {
    if (setup.wake) setup.wake();
    std::vector<loom::BridgeEvent> events;
    while (closed.empty()) {
      Clock::time_point until = Clock::now() + std::chrono::hours(1);
      {
        std::lock_guard lock(m);
        if (stop) return;
        for (const Out& o : std::exchange(out, {})) {
          if (o.to.all) client->publish(o.ask, o.payload);
          else if (!o.to.role.empty()) client->send_to_role(o.to.role, o.ask, o.payload, !o.answers);
          else client->send(o.to.weave, o.ask, o.payload, !o.answers);
          if (o.to.all) end(o.ask, Arrival::Kind::Done, "said to all who hear it"); // Loom follows no publication
        }
        for (const ShapeName& s : std::exchange(wanted, {}))
          if (asked.insert(s).second) client->describe(s.first, s.second);
        const auto now = Clock::now();
        std::vector<std::uint64_t> late;
        for (const auto& [ask, o] : open) {
          if (o.until <= now) late.push_back(ask);
          else until = std::min(until, o.until);
        }
        for (const std::uint64_t ask : late) end(ask, Arrival::Kind::NotKnown, "no answer came in time");
        if (!late.empty() && setup.wake) setup.wake();
      }
      events.clear();
      client->poll(events);
      if (!events.empty()) {
        std::unique_lock lock(m);
        for (loom::BridgeEvent& e : events) arrived(std::move(e));
        const bool something = !in.empty() || !closed.empty();
        lock.unlock();
        if (something && setup.wake) setup.wake();
        continue; // there may be more, and what it needs asked for
      }
      const loom::host::WaitSet on = client->wait_set();
      const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(until - Clock::now()).count();
      poked.wait(on.handles, on.writable, int(std::clamp<std::int64_t>(left + 1, 0, 3600'000)));
    }
  }

  // ---- what arrives, under the lock ----

  void arrived(loom::BridgeEvent e) {
    using Kind = loom::BridgeEvent::Kind;
    switch (e.kind) {
    case Kind::Weaves:
      heard.clear();
      for (const auto& w : e.weaves)
        for (const auto& [name, version] : w.accepts) {
          auto& all = heard[name];
          if (std::ranges::find(all, version) == all.end()) all.insert(std::ranges::upper_bound(all, version), version);
        }
      absent.clear(); // who has just come may know what nobody did
      break;
    case Kind::Schema: learn(e.payload); break;
    case Kind::SchemaNone:
      absent.insert({e.shape, e.version});
      asked.erase({e.shape, e.version});
      std::erase_if(unread, [&](const loom::BridgeEvent& u) {
        const loom::Unverified v = loom::parse(u.payload);
        if (v.claimed_name() != e.shape || v.claimed_version() != e.version) return false;
        end(u.correlation, Arrival::Kind::NotKnown, "an answer came in a shape the session does not describe, " + e.shape);
        return true;
      });
      break;
    case Kind::SendRefused: end(e.correlation, Arrival::Kind::Refused, "Loom did not take it: " + e.reason); break;
    case Kind::Settled:
      if (const auto o = open.find(e.correlation); o != open.end() && !o->second.answers)
        end(e.correlation, Arrival::Kind::Done, "delivered");
      break;
    case Kind::Delivered: delivered(std::move(e)); break;
    case Kind::Denied: closed = "the session did not let you in: " + e.reason; break;
    case Kind::Disconnected: closed = "the session closed its door"; break;
    default: break;
    }
  }

  /// A shape from its description, when all the shapes in it are known; else those are asked for.
  bool make_out(const loom::Value& desc) {
    const bool is_union = desc.schema().name() == loom::union_desc_schema()->name();
    bool all_known = true;
    each_inner(desc, [&](const ShapeName& inner) {
      if (shapes->lookup(inner.first, inner.second)) return;
      all_known = false;
      wanted.insert(inner);
    });
    if (!all_known) return false;
    try {
      const auto s = is_union ? loom::decode_union(desc, *shapes) : loom::decode_schema(desc, *shapes);
      if (!shapes->lookup(s->name(), s->version())) shapes->register_schema(s);
    } catch (const std::exception&) {
      // It cannot be made out by this terminal: whoever waits for it hears "not known" in time.
    }
    return true;
  }

  /// The shapes a description names inside it.
  template <class F>
  static void each_inner(const loom::Value& v, const F& f) {
    const loom::Cell *name = v.get("ref_name"), *version = v.get("ref_version");
    if (name && version) f(ShapeName{name->as_text(), std::uint32_t(version->as_int())});
    const auto look = [&](const auto& self, const loom::Cell& c) -> void {
      if (c.is(loom::Kind::Message)) each_inner(*c.as_message(), f);
      else if (c.is(loom::Kind::List))
        for (const loom::Cell& each : c.as_list()) self(self, each);
    };
    for (std::size_t i = 0; i < v.field_count(); ++i)
      if (const loom::Cell* c = v.at(i)) look(look, *c);
  }

  void learn(const std::string& payload) {
    const loom::Unverified u = loom::parse(payload);
    const bool is_union = u.claimed_name() == loom::union_desc_schema()->name();
    loom::Admission a = loom::admit(u, is_union ? loom::union_desc_schema() : loom::schema_desc_schema());
    if (!a.ok()) return;
    half_known.push_back(std::move(a).value());
    // One that is made out may be what another waited for.
    for (bool more = true; more;) {
      more = false;
      for (loom::Value& desc : std::exchange(half_known, {})) {
        if (make_out(desc)) more = true;
        else half_known.push_back(std::move(desc));
      }
    }
    for (loom::BridgeEvent& e : std::exchange(unread, {})) delivered(std::move(e));
  }

  void delivered(loom::BridgeEvent e) {
    const loom::Unverified u = loom::parse(e.payload);
    const auto shape = shapes->lookup(u.claimed_name(), u.claimed_version());
    if (!shape) {
      if (unread.size() >= setup.most_words) return void(++lost);
      wanted.insert({std::string(u.claimed_name()), u.claimed_version()});
      unread.push_back(std::move(e));
      return;
    }
    loom::Admission a = loom::admit(u, shape);
    if (!a.ok()) return;
    loom::Value v = std::move(a).value();
    if (e.dispatch_refused) return end(e.correlation, Arrival::Kind::Refused, "Loom refused it: " + text_of(v, "reason"), v, &e);
    if (const auto o = open.find(e.correlation); e.answers_ask && o != open.end()) {
      if (v.schema().name() == "zen.Refused") return end(e.correlation, Arrival::Kind::Refused, text_of(v, "reason"), v, &e);
      return end(e.correlation, Arrival::Kind::Answer, "", v, &e);
    }
    put({Arrival::Kind::Word, 0, std::move(v), "", e.sender, e.authored_role});
  }
};

Link::Link(Setup setup) : _(std::make_unique<Impl>(std::move(setup))) {}
Link::~Link() = default;

std::uint64_t Link::ask(const To& to, const loom::Value& message, double seconds) { return _->post(to, message, true, seconds); }
std::uint64_t Link::send(const To& to, const loom::Value& message) { return _->post(to, message, false, 30); }

bool Link::session_runs(const std::filesystem::path& home) {
  // The door's file outlives a session that crashed, so it is the process it names that is looked for.
  const auto door = read_kept(home / "door.json");
  return process_runs(std::strtoul(text_at(door ? &*door : nullptr, "pid").c_str(), nullptr, 10));
}

Standing Link::standing() const {
  std::lock_guard lock(_->m);
  return _->standing;
}

std::shared_ptr<const loom::Schema> Link::shape(const std::string& name, std::uint32_t version) {
  std::lock_guard lock(_->m);
  if (version == 0) {
    const auto h = _->heard.find(name);
    version = h == _->heard.end() || h->second.empty() ? 1 : h->second.back();
  }
  if (auto s = _->shapes->lookup(name, version)) return s;
  if (_->standing.connected && !_->absent.contains({name, version}) && !_->asked.contains({name, version})) {
    _->wanted.insert({name, version});
    _->poked.raise();
  }
  return nullptr;
}

bool Link::no_such_shape(const std::string& name, std::uint32_t version) const {
  std::lock_guard lock(_->m);
  if (version == 0) {
    const auto h = _->heard.find(name);
    version = h == _->heard.end() || h->second.empty() ? 1 : h->second.back();
  }
  return _->absent.contains({name, version});
}

std::map<std::string, std::vector<std::uint32_t>> Link::heard() const {
  std::lock_guard lock(_->m);
  return _->heard;
}

std::vector<Arrival> Link::take(std::size_t* lost) {
  std::lock_guard lock(_->m);
  if (lost) *lost = std::exchange(_->lost, 0);
  _->words_held = 0;
  std::vector<Arrival> out(std::make_move_iterator(_->in.begin()), std::make_move_iterator(_->in.end()));
  _->in.clear();
  return out;
}

} // namespace terminal
