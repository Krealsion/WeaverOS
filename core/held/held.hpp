#pragma once

// Putting a weave's state down on disk, and picking it up again, so that what was running comes
// back after its host restarts. Nothing is asked of the weave: every Loom weave already has a
// state, read with `Switchboard::snapshot_bytes` and put back with `Switchboard::swap_state`, which
// gates it against the weave's state shape. A zengine stage's state is its whole `ZEN_KEEP` stack.
//
//   living::Held held("C:/the-session/held");
//   held.pick_up(bus, id, "garden");   // just after the weave is loaded
//   held.put_down(bus, id, "garden");  // now and then, and when the host closes
//
// Each weave is one file, `<folder>/<name>.held`, holding the bytes Loom gave. A file is written
// whole or not at all. Bytes the gate refuses are moved aside, never lost.

#include <zen/switchboard.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace living {

/// Whether two are the same, told by a number: the same one in every build and on every PC. It is no proof against somebody who wants them to be.
std::uint64_t fingerprint(std::string_view bytes);

class Held {
public:
  explicit Held(std::filesystem::path folder);

  struct PutDown {
    enum class Was { Written, Unchanged, Failed } was = Was::Failed;
    std::size_t bytes = 0;
    std::string words; ///< what happened, said for a log
  };
  /// Write the weave's state, unless it is what was last written for that name.
  PutDown put_down(loom::Switchboard& bus, loom::WeaveId id, std::string_view name);

  struct PickUp {
    enum class Was { PickedUp, NothingKept, Refused, Fell, Failed } was = Was::Failed; ///< Fell: over what it was given back
    std::size_t bytes = 0;
    std::filesystem::path aside; ///< where refused bytes were moved, or the old ones kept after an upgrade
    bool upgraded = false;       ///< picked up after the weave's upgrade made it the new shape
    std::string words;           ///< what happened, said for a log
  };
  /// Give the weave the state last put down for that name. When there is none, or the gate
  /// refuses it, or the weave falls over it, it keeps the state it was loaded with. What is kept and cannot be read is moved
  /// aside before anything is put down for that name again, or stays, and then nothing is.
  PickUp pick_up(loom::Switchboard& bus, loom::WeaveId id, std::string_view name);

  /// Old bytes to new, or nothing (see upgrade.hpp).
  using Upgrade = std::function<std::optional<std::string>(std::string_view)>;
  /// As above, but when the gate refuses what was kept, `upgrade` is asked to make it the new
  /// shape, and what it makes is tried through the same gate. After an upgrade the old file is
  /// kept beside it, `.before-upgrade-<when>`, and the new bytes take its place.
  PickUp pick_up(loom::Switchboard& bus, loom::WeaveId id, std::string_view name, const Upgrade& upgrade);
  /// As above, with the upgrade the weave's library exports (`LIVING_UPGRADE`), if it has one.
  PickUp pick_up(loom::Switchboard& bus, loom::WeaveId id, std::string_view name,
                 const std::filesystem::path& library);

  /// What a weave kept, and falls over as it is given back: into a file beside its own, `.refused-<when>`, which is said, and its own
  /// goes. Empty when it could not be written; then its own stays.
  std::filesystem::path set_aside(std::string_view name, std::string_view bytes);

  /// What this name kept was taken away or is another now, by somebody else than this.
  void forget(std::string_view name);

  /// The file a name is kept in. A name is letters, digits, `.`, `-` and `_`.
  std::filesystem::path file_of(std::string_view name) const;
  static bool good_name(std::string_view name);
  /// A name as a file's or folder's: a capital is written `^` and its small letter, since Windows makes
  /// no difference between names that differ in case alone.
  static std::string file_name(std::string_view name);
  const std::filesystem::path& folder() const { return _folder; }

private:
  std::filesystem::path _folder;
  std::set<std::string, std::less<>> _unread; ///< kept, and not read when they were picked up: never written over
  std::map<std::string, std::uint64_t, std::less<>> _last; ///< a fingerprint of what each name last wrote
};

} // namespace living
