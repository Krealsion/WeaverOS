// What cmake/piece_settings.cmake makes of an options.json, built twice: once as values that are kept, and once firm, as constants. The
// code that uses them is the same, and so is this test.
#include <settings.hpp>

#include <zengine/kept.hpp>
#include <zengine/rehearsal.hpp>

#include <type_traits>

namespace {
template <class T>
concept has_letters = requires(const T s) { s.letters; };
template <class T>
concept has_leters = requires(const T s) { s.leters; };
static_assert(has_letters<Settings>);
static_assert(!has_leters<Settings>, "a slip in a name does not compile");
static_assert(std::is_same_v<std::remove_const_t<decltype(Settings::grows_in)>, double> && std::is_same_v<std::remove_const_t<decltype(Settings::evening)>, std::int64_t> && std::is_same_v<std::remove_const_t<decltype(Settings::grass)>, zen::Color>);
#if FIRM
static_assert(Settings::letters == 14 && Settings::grows_in == 20.0 && Settings::grass == zen::Color::hex(0x6fae5a), "each is known as it is compiled");
static_assert(std::is_empty_v<Settings>, "and takes no room");
#endif

/// As an application has it.
struct Garden {
  int watered = 3;
  Settings settings;
  double after(int steps) const { return settings.grows_in * steps; }
  ZEN_KEEP(watered, settings);
};
} // namespace

ZEN_TEST("what its maker meant is there by its name, whether it can be set or is settled") {
  const Garden g;
  ZEN_CHECK_SAME(g.after(4), 80.0);
  ZEN_CHECK_SAME(g.settings.letters + g.settings.evening, 32);
  ZEN_CHECK(g.settings.hedgehog_x == 446 && g.settings.hedgehog_y == 252);
}

ZEN_TEST("what can be set is kept under its names, and what is settled is not there to be changed") {
  Garden g;
  zen::Kept all = zen::Keeper::save(g);
#if FIRM
  ZEN_CHECK(all.find("settings") && !all.at("settings/letters"));
#else
  ZEN_CHECK(all.at("settings/letters") && all.at("settings/letters")->as_whole() == 14);
  *all.at("settings/letters") = zen::Kept(std::int64_t(20));
  zen::Keeper::load(all, g);
  ZEN_CHECK_SAME(g.settings.letters, 20);
#endif
}
