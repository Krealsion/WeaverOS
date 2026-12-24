# living-places: where applications are to be had, and what a place says when it is asked (places.hpp).
#
# The list that comes with WeaverOS is in the program, so that whoever has the program has it: applications/places.json, as bytes.
set(list "${PROJECT_SOURCE_DIR}/applications/places.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${list}")
file(READ "${list}" bytes HEX)
string(REGEX REPLACE "(..)" "'\\\\x\\1'," bytes "${bytes}")
# The tutorial that is handed out with it, by the sum of its .zip: so the program knows it from any other that is called so.
set(tutorial "")
if(WEAVEROS_FIRST_STEPS)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${WEAVEROS_FIRST_STEPS}")
  file(SHA256 "${WEAVEROS_FIRST_STEPS}" tutorial)
endif()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/came_with.cpp" @ONLY CONTENT "// Made out of applications/places.json as this is configured.
#include <places.hpp>
namespace living::places {
std::string came_with() {
  static constexpr char bytes[] = {@bytes@};
  return {bytes, sizeof bytes};
}
std::string tutorial_sum() { return \"@tutorial@\"; }
} // namespace living::places
")
add_library(living-places STATIC places.cpp places.hpp "${CMAKE_CURRENT_BINARY_DIR}/came_with.cpp")
target_include_directories(living-places PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${PROJECT_SOURCE_DIR}/session")
target_link_libraries(living-places PUBLIC living-fetch PRIVATE living-apps living-home)
if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(living-places)
endif()

if(PROJECT_IS_TOP_LEVEL AND COMMAND zen_add_test) # a piece's ctest has the piece's own
  zen_add_test(test-living-places test_places.cpp)
  target_link_libraries(test-living-places PRIVATE living-places)
endif()
