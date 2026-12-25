# The themes that come with WeaverOS, in the program itself: terminal/themes/*.theme, as bytes, in the order of `themes`.
function(weaveros_themes out folder)
  set(list "")
  set(texts "")
  foreach(name ${ARGN})
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${folder}/${name}.theme")
    file(READ "${folder}/${name}.theme" bytes HEX)
    string(REGEX REPLACE "(..)" "'\\\\x\\1'," bytes "${bytes}")
    string(MAKE_C_IDENTIFIER "${name}_" called)
    string(APPEND texts "constexpr char ${called}[] = {${bytes}};\n")
    string(APPEND list "    {\"${name}\", {${called}, sizeof ${called}}},\n")
  endforeach()
  file(CONFIGURE OUTPUT "${out}" @ONLY CONTENT "// Made out of terminal/themes as this is configured.
#include <themes.hpp>

#include <algorithm>
#include <utility>

namespace terminal {
namespace {
@texts@constexpr std::pair<std::string_view, std::string_view> all[] = {
@list@};
} // namespace

std::string_view came_with(std::string_view name) {
  const auto at = std::ranges::find(all, name, &std::pair<std::string_view, std::string_view>::first);
  return at == std::end(all) ? std::string_view{} : at->second;
}
const std::vector<std::string>& came_with() {
  static const std::vector<std::string> names = [] {
    std::vector<std::string> out;
    for (const auto& each : all) out.emplace_back(each.first);
    return out;
  }();
  return names;
}
} // namespace terminal
")
endfunction()
