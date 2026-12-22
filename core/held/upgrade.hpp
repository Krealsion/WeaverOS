#pragma once
// A weave's kept state through a change of its shape. Loom's gate refuses bytes of another shape,
// so a weave that grows a field would come back with nothing. Its library can say how the old
// shape becomes the new one, with the old shape kept in its source:
//
//   namespace v1 { struct Book { ... ZEN_SHAPE(Book, 1, ZEN_FIELDS(...)); }; }
//
//   LIVING_UPGRADE(bytes) {
//     if (auto made = living::upgrade_from<v1::Book>(bytes, [](v1::Book old) { Book b; ...; return b; }))
//       return made;
//     return std::nullopt; // not a shape this library knows
//   }
//
// `Held::pick_up(bus, id, name, library)` calls it when the gate refuses what was kept, and tries
// what it makes through the same gate. Several old shapes may be tried in turn, oldest last.
#include <zen/kernel/abi.h>
#include <zen/serialize.hpp>
#include <zen/weave/shape.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace living {

/// The bytes of `Old` turned into the bytes of what `to_new` makes of it; nothing when the bytes
/// are not an `Old`.
template <class Old, class F>
std::optional<std::string> upgrade_from(std::string_view bytes, F&& to_new) {
  const loom::Admission a = loom::admit(loom::parse(bytes), loom::schema_of<Old>());
  if (!a.ok()) return std::nullopt;
  return loom::serialize(loom::to_value(to_new(loom::from_value<Old>(a.value()))));
}

/// The function a library exports: 1 when it gave `put` the new bytes, 0 when it could not.
using UpgradeAbi = int (*)(const char* old, std::size_t size, void (*put)(void* to, const char*, std::size_t),
                           void* to);
inline constexpr const char* upgrade_symbol = "living_upgrade";

} // namespace living

#define LIVING_UPGRADE(bytes)                                                                     \
  static std::optional<std::string> living_upgrade_body(std::string_view bytes);                  \
  extern "C" ZEN_KERNEL_EXPORT int living_upgrade(const char* old, std::size_t size,              \
                                                  void (*put)(void*, const char*, std::size_t),   \
                                                  void* to) {                                     \
    try {                                                                                         \
      const auto made = living_upgrade_body(std::string_view(old, size));                         \
      if (!made) return 0;                                                                        \
      put(to, made->data(), made->size());                                                        \
      return 1;                                                                                   \
    } catch (...) {                                                                               \
      return 0;                                                                                   \
    }                                                                                             \
  }                                                                                               \
  static std::optional<std::string> living_upgrade_body(std::string_view bytes)
