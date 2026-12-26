// A weave's state put down, a new board, the same weave picked up; and what happens when the
// shape no longer fits, when nothing was kept, and when nothing changed.

#include "held.hpp"
#include "upgrade.hpp"

#include <zen/weave.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace fs = std::filesystem;

struct Bump {
  std::int64_t by = 1;
  ZEN_SHAPE(Bump, 1, ZEN_FIELDS(by));
};

struct Count {
  std::int64_t n = 0;
  std::string name;
  ZEN_SHAPE(Count, 1, ZEN_FIELDS(n, name));
};
class Counter : public loom::WeaveBase<Counter, Count, loom::Accept<Bump>> {
public:
  void on(const Bump& b, loom::Mail&) { state_.n += b.by; }
  Count& state() { return state_; }
};

// The same weave's state after its code changed its shape.
namespace v2 {
struct Count {
  double n = 0;
  ZEN_SHAPE(Count, 2, ZEN_FIELDS(n));
};
} // namespace v2
using CountV2 = v2::Count;
class CounterV2 : public loom::WeaveBase<CounterV2, CountV2, loom::Accept<Bump>> {
public:
  void on(const Bump& b, loom::Mail&) { state_.n += double(b.by); }
  CountV2& state() { return state_; }
};

/// Which falls over what it is given back, as a boxed one does that looks something up by it.
class Falls : public Counter {
public:
  void revive(const loom::Value&) override { throw std::runtime_error("it fell"); }
};

static int failures = 0;
#define CHECK(x)                                                                                   \
  do {                                                                                             \
    if (!(x)) std::printf("FAILED line %d: %s\n", __LINE__, #x), ++failures;                       \
  } while (0)

template <class W>
static std::pair<loom::WeaveId, W*> mount(loom::Switchboard& bus) {
  auto w = std::make_unique<W>();
  W* raw = w.get();
  const auto grant = loom::emit_default_grant(*raw);
  return {bus.register_weave(std::move(w), grant, "counter"), raw};
}

int main() {
  const fs::path folder = fs::temp_directory_path() / "living-held-test";
  fs::remove_all(folder);
  living::Held held(folder);

  { // nothing kept yet
    loom::Switchboard bus;
    auto [id, w] = mount<Counter>(bus);
    const auto r = held.pick_up(bus, id, "counter");
    CHECK(r.was == living::Held::PickUp::Was::NothingKept);
    CHECK(w->state().n == 0);
  }
  { // put down, then unchanged
    loom::Switchboard bus;
    auto [id, w] = mount<Counter>(bus);
    bus.send(id, loom::Message(loom::to_value(Bump{5})));
    bus.send(id, loom::Message(loom::to_value(Bump{2})));
    bus.drain_until_idle();
    w->state().name = "seven";
    CHECK(w->state().n == 7);
    const auto a = held.put_down(bus, id, "counter");
    std::printf("%s\n", a.words.c_str());
    CHECK(a.was == living::Held::PutDown::Was::Written);
    CHECK(fs::exists(held.file_of("counter")));
    CHECK(!fs::exists(fs::path(held.file_of("counter")) += ".writing"));
    const auto b = held.put_down(bus, id, "counter");
    CHECK(b.was == living::Held::PutDown::Was::Unchanged);
  }
  { // one that falls over what it kept has nothing of it, and it is set aside, and never lost
    loom::Switchboard bus;
    auto [id, w] = mount<Counter>(bus);
    w->state().n = 5;
    CHECK(held.put_down(bus, id, "falls").was == living::Held::PutDown::Was::Written);
    loom::Switchboard again;
    auto [other, f] = mount<Falls>(again);
    const auto r = held.pick_up(again, other, "falls");
    std::printf("%s\n", r.words.c_str());
    CHECK(r.was == living::Held::PickUp::Was::Fell);
    CHECK(!fs::exists(held.file_of("falls")) && fs::exists(r.aside) && fs::file_size(r.aside) == r.bytes);
    CHECK(held.put_down(again, other, "falls").was == living::Held::PutDown::Was::Written); // and goes on as any other
  }
  { // names that differ in case are two, though Windows makes no difference between them
    loom::Switchboard bus;
    auto [id, w] = mount<Counter>(bus);
    CHECK(held.pick_up(bus, id, "Counter").was == living::Held::PickUp::Was::NothingKept);
    CHECK(held.put_down(bus, id, "Counter").was == living::Held::PutDown::Was::Written);
    CHECK(held.file_of("Counter").filename() == "^counter.held");
  }
#if defined(_WIN32)
  { // what cannot be read is not written over: it stays while it is held, and is moved aside after
    living::Held late(folder); // as after a restart
    loom::Switchboard bus;
    auto [id, w] = mount<Counter>(bus);
    const fs::path file = late.file_of("counter");
    const HANDLE holds = CreateFileW(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(late.pick_up(bus, id, "counter").was == living::Held::PickUp::Was::Failed);
    CHECK(late.put_down(bus, id, "counter").was == living::Held::PutDown::Was::Failed);
    CloseHandle(holds);
    CHECK(late.put_down(bus, id, "counter").was == living::Held::PutDown::Was::Written);
    fs::path aside;
    for (const auto& e : fs::directory_iterator(folder))
      if (e.path().filename().string().starts_with("counter.held.unread-")) aside = e.path();
    CHECK(!aside.empty());
    if (!aside.empty()) fs::rename(aside, file); // back, for the cases below
  }
#endif
  { // a new board: picked up as it was
    loom::Switchboard bus;
    auto [id, w] = mount<Counter>(bus);
    const auto r = held.pick_up(bus, id, "counter");
    std::printf("%s\n", r.words.c_str());
    CHECK(r.was == living::Held::PickUp::Was::PickedUp);
    CHECK(w->state().n == 7);
    CHECK(w->state().name == "seven");
    // and it goes on from there
    bus.send(id, loom::Message(loom::to_value(Bump{1})));
    bus.drain_until_idle();
    CHECK(w->state().n == 8);
    // a second put-down over the first replaces it
    CHECK(held.put_down(bus, id, "counter").was == living::Held::PutDown::Was::Written);
  }
  { // the shape changed: refused, set aside, the weave keeps its own start
    loom::Switchboard bus;
    auto [id, w] = mount<CounterV2>(bus);
    const auto r = held.pick_up(bus, id, "counter");
    std::printf("%s\n", r.words.c_str());
    CHECK(r.was == living::Held::PickUp::Was::Refused);
    CHECK(w->state().n == 0);
    CHECK(!r.aside.empty() && fs::exists(r.aside));
    CHECK(!fs::exists(held.file_of("counter")));
  }
  { // the shape changed, and the weave knows how the old becomes the new: picked up upgraded
    { // first something of the old shape to upgrade
      loom::Switchboard bus;
      auto [id, w] = mount<Counter>(bus);
      w->state().n = 7;
      CHECK(held.put_down(bus, id, "grows").was == living::Held::PutDown::Was::Written);
    }
    const living::Held::Upgrade upgrade = [](std::string_view bytes) {
      return living::upgrade_from<Count>(bytes, [](const Count& old) { return CountV2{.n = double(old.n) + 0.5}; });
    };
    loom::Switchboard bus;
    auto [id, w] = mount<CounterV2>(bus);
    const auto r = held.pick_up(bus, id, "grows", upgrade);
    std::printf("%s\n", r.words.c_str());
    CHECK(r.was == living::Held::PickUp::Was::PickedUp);
    CHECK(r.upgraded);
    CHECK(w->state().n == 7.5);
    CHECK(!r.aside.empty() && fs::exists(r.aside));  // the old kept
    CHECK(fs::exists(held.file_of("grows")));         // and the new in its place
    // a new board of the new shape picks it up as it is, with no upgrade
    loom::Switchboard again;
    auto [id2, w2] = mount<CounterV2>(again);
    const auto r2 = held.pick_up(again, id2, "grows", upgrade);
    CHECK(r2.was == living::Held::PickUp::Was::PickedUp && !r2.upgraded && w2->state().n == 7.5);
  }
  { // an upgrade that does not know the old shape: refused and set aside, as with none
    { loom::Switchboard bus; auto [id, w] = mount<Counter>(bus); (void)held.put_down(bus, id, "unknown"); }
    loom::Switchboard bus;
    auto [id, w] = mount<CounterV2>(bus);
    const auto r = held.pick_up(bus, id, "unknown", [](std::string_view) { return std::optional<std::string>(); });
    std::printf("%s\n", r.words.c_str());
    CHECK(r.was == living::Held::PickUp::Was::Refused && !r.upgraded && w->state().n == 0);
    CHECK(!fs::exists(held.file_of("unknown")));
  }
  { // a library with no upgrade, or none at all: as before
    { loom::Switchboard bus; auto [id, w] = mount<Counter>(bus); (void)held.put_down(bus, id, "nolib"); }
    loom::Switchboard bus;
    auto [id, w] = mount<CounterV2>(bus);
    CHECK(held.pick_up(bus, id, "nolib", fs::path("no-such-library.dll")).was == living::Held::PickUp::Was::Refused);
  }
  { // refused twice in one second: both are kept
    loom::Switchboard bus;
    auto [id, w] = mount<CounterV2>(bus);
    std::ofstream(held.file_of("twice"), std::ios::binary) << "first";
    const auto a = held.pick_up(bus, id, "twice");
    std::ofstream(held.file_of("twice"), std::ios::binary) << "second";
    const auto b = held.pick_up(bus, id, "twice");
    CHECK(a.aside != b.aside && fs::exists(a.aside) && fs::exists(b.aside));
  }
  { // garbage on disk: refused too, never thrown
    fs::create_directories(folder);
    std::ofstream(held.file_of("junk"), std::ios::binary) << "not loom bytes";
    loom::Switchboard bus;
    auto [id, w] = mount<Counter>(bus);
    const auto r = held.pick_up(bus, id, "junk");
    std::printf("%s\n", r.words.c_str());
    CHECK(r.was == living::Held::PickUp::Was::Refused);
  }
  { // taken away by somebody else, and told of it: the same state is put down again
    loom::Switchboard bus;
    auto [id, w] = mount<Counter>(bus);
    CHECK(held.put_down(bus, id, "gone").was == living::Held::PutDown::Was::Written);
    fs::remove(held.file_of("gone"));
    CHECK(held.put_down(bus, id, "gone").was == living::Held::PutDown::Was::Unchanged);
    held.forget("gone");
    CHECK(held.put_down(bus, id, "gone").was == living::Held::PutDown::Was::Written && fs::exists(held.file_of("gone")));
  }
  { // names that would reach out of the folder
    loom::Switchboard bus;
    auto [id, w] = mount<Counter>(bus);
    CHECK(held.put_down(bus, id, "../x").was == living::Held::PutDown::Was::Failed);
    CHECK(held.pick_up(bus, id, "a/b").was == living::Held::PickUp::Was::Failed);
    CHECK(!living::Held::good_name(""));
    CHECK(living::Held::good_name("zengine.game"));
  }
  fs::remove_all(folder);
  std::printf(failures ? "%d FAILED\n" : "all held cases pass\n", failures);
  return failures ? 1 : 0;
}
