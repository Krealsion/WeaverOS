// check-weave: a weave with no window, for the checks. It counts what it is told, and says how many.

#include <zen/kernel/export.hpp>
#include <zen/weave/weave.hpp>

#include <cstdint>

namespace {

struct Tally {
  std::int64_t n = 0;
  ZEN_SHAPE(Tally, 1, ZEN_FIELDS(n));
};
struct Tell {
  std::int64_t by = 1;
  ZEN_SHAPE(Tell, 1, ZEN_FIELDS(by));
};

class Teller final : public loom::WeaveBase<Teller, Tally, loom::Accept<Tell>, loom::Emit<Tally>> {
public:
  void on(const Tell& m, loom::Mail& mail) {
    state_.n += m.by;
    (void)mail.answer(state_);
  }
};

} // namespace

ZEN_EXPORT_WEAVE(Teller)
