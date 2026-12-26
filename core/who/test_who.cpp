// The table of who may say what: how somebody counts, by how they stand; that each row can be told from the others, and says something to who is
// refused; and that a word is decided about in one place, or in none.

#include "who.hpp"

#include <zengine/rehearsal.hpp>

#include <format>
#include <set>

using namespace living::who;

namespace {
constexpr Standing agent{}, a_person{.person = true}, by_a_pass{.pass = true}, person_by_a_pass{.person = true, .pass = true};
constexpr Standing where_nobody_is{.nobody = true}, and_by_a_pass{.nobody = true, .pass = true};

// Known as it is compiled: nothing of it is asked of a session.
static_assert(!is(Who::person, agent) && is(Who::person, a_person) && is(Who::person, where_nobody_is));
static_assert(!is(Who::named, agent) && is(Who::named, a_person) && !is(Who::named, where_nobody_is));
static_assert(is(Who::this_account, agent) && !is(Who::this_account, by_a_pass) && !is(Who::this_account, person_by_a_pass));
static_assert(is(Who::this_account_or_person, agent) && !is(Who::this_account_or_person, by_a_pass) && is(Who::this_account_or_person, person_by_a_pass) && is(Who::this_account_or_person, and_by_a_pass));

static_assert(decided("living.Drop") && decided("living.Unload") && decided("living.Answered"));
static_assert(!decided("living.SomethingNew") && !decided(""), "a word that nobody has decided about is seen");
} // namespace

ZEN_TEST("each rule has a row of its own, and each row says something to who is refused") {
  std::set<Rule> seen;
  for (const Row& r : rows) {
    ZEN_CHECK(seen.insert(r.rule).second);
    ZEN_CHECK(!r.what.empty() && !r.words.empty());
    ZEN_CHECK(r.who != Who{} || r.asked == Asked::first || r.when != When::always); // what is known at once is asked at once
  }
}

ZEN_TEST("no word stands in two places") {
  std::set<std::string_view> seen;
  for (const auto& word : anybodys) ZEN_CHECK(seen.insert(word).second);
  for (const auto& word : the_sessions) ZEN_CHECK(seen.insert(word).second);
  for (const Row& r : rows) ZEN_CHECK(!seen.contains(r.word));
}

ZEN_TEST("who is refused hears it about what they named, as often as it is said") {
  ZEN_CHECK(no(Rule::drop, "garden").find("`close garden` closes it") != std::string::npos);
  const std::string both = no(Rule::load_other_files, "garden");
  ZEN_CHECK(both.starts_with("'garden' is installed") && both.find("`launch garden`") != std::string::npos && both.find("{}") == std::string::npos);
  ZEN_CHECK(no(Rule::load_elsewhere, "{}").find("'{}'") != std::string::npos); // and what they named is not looked into
}
