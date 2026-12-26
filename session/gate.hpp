#pragma once

// The desk's gate. Whatever a guest says to the desk comes through here first: core/who has a row for what is not everybody's, and
// a row has a test for when it is about what was said. The tests are here, and nothing else asks them. A row that has none for its word does not
// compile, so that nobody passes because a test is missing.

#include "living.hpp"

#include <who.hpp>
#include <zen/weave/weave.hpp>

#include <algorithm>
#include <optional>
#include <string>
#include <type_traits>

namespace living {

/// Whether `get` is asked for by an address, and not by a name of the list. A .zip is neither, which `get` says to everybody.
bool is_an_address(const std::string& asked);
/// Whether there is no library at this path that can be loaded. Nothing is asked of an empty one.
bool names_no_library(const std::string& path);
/// Whether a path is on a disk of this PC (system.hpp).
bool on_a_disk_here(const std::string& path);
bool root_is_here();             ///< there is root on this system
bool programs_presses_are_told(); ///< and the dialog tells a program's press from a hand's

template <class M> constexpr bool names_a_path = requires(const M& m) { m.path; } || requires(const M& m) { m.core; };
template <class M> std::string path_in(const M& m) {
  if constexpr (requires { m.path; }) return m.path;
  else return m.core;
}

template <class M> consteval bool has_a_test(who::When when) {
  switch (when) {
  case who::When::always: return true;
  case who::When::as_it_was: return requires(const M& m) { m.as_it_was; };
  case who::When::an_address: return std::is_same_v<M, msg::Get>;
  case who::When::elsewhere:
  case who::When::no_library: return names_a_path<M>;
  case who::When::it_changes: return std::is_same_v<M, msg::Presses>;
  case who::When::there_is_no_root: return std::is_same_v<M, msg::Lift>;
  default: return false; // which is known on the way alone
  }
}

/// What they named, when that test holds for what they said; or nothing.
template <class M> std::optional<std::string> what_it_is_about(who::When when, const M& m) {
  std::string named;
  if constexpr (requires { m.name; }) named = m.name;
  switch (when) {
  case who::When::always: return named;
  case who::When::as_it_was:
    if constexpr (requires { m.as_it_was; })
      if (m.as_it_was) return named;
    break;
  case who::When::an_address:
    if constexpr (std::is_same_v<M, msg::Get>)
      if (is_an_address(m.name)) return named;
    break;
  case who::When::elsewhere:
    if constexpr (names_a_path<M>)
      if (!on_a_disk_here(path_in(m))) return path_in(m);
    if constexpr (requires { m.assets; })
      if (!on_a_disk_here(m.assets)) return m.assets;
    break;
  case who::When::no_library:
    if constexpr (names_a_path<M>)
      if (names_no_library(path_in(m))) return path_in(m);
    break;
  case who::When::it_changes:
    if constexpr (std::is_same_v<M, msg::Presses>)
      if (programs_presses_are_told() && !m.how.empty()) return m.how;
    break;
  case who::When::there_is_no_root:
    if (!root_is_here()) return named;
    break;
  default: break;
  }
  return {};
}

/// Whether each row about this word that is asked first can be asked.
template <class M> consteval bool can_be_asked() {
  return std::ranges::all_of(who::rows, [](const who::Row& r) { return r.word != M::zen_name || r.asked != who::Asked::first || has_a_test<M>(r.when); });
}
/// Whether somebody has decided about each word that is heard there.
template <class... M> consteval bool all_decided(loom::Accept<M...>) { return (who::decided(M::zen_name) && ...); }

} // namespace living
