// check-wants: check-piece as a version that says of itself that it wants more: the network, and to write letters. Zengine has no word for that,
// but whoever makes a library can say it to Loom, and kit/checks/theirs.py has to have one that does.
#include <zengine.hpp>

#if defined(ZENGINE_AS_WEAVE)
#undef ZEN_GAME
#define ZEN_GAME(...)                                                                                                          \
  namespace zen_the_game {                                                                                                     \
  class Game final : public ::zen::Stage<__VA_ARGS__> {                                                                        \
  public:                                                                                                                      \
    std::optional<loom::CapabilityAsk> zen_requested_capabilities() const { return loom::CapabilityAsk{true, "", {"living.mail"}}; } \
  };                                                                                                                           \
  }                                                                                                                            \
  ZEN_EXPORT_WEAVE(zen_the_game::Game)
#endif

#include "piece.cpp"
