# living-apps: the applications that are installed in a session's home, each version whole or not there
# (folder.hpp), what each of them kept before another build came (copies.hpp), and a .zip read by us and by no program of the system's (zip.hpp).
add_library(living-apps STATIC folder.cpp folder.hpp copies.cpp copies.hpp missing.cpp missing.hpp zip.cpp zip.hpp)
target_include_directories(living-apps PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${PROJECT_SOURCE_DIR}/session")
target_link_libraries(living-apps PUBLIC zengine loom::core living-home PRIVATE living-held)
if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(living-apps)
endif()

if(PROJECT_IS_TOP_LEVEL AND COMMAND zen_add_test) # a piece's ctest has the piece's own
  zen_add_test(test-living-apps test_apps.cpp)
  target_include_directories(test-living-apps PRIVATE "${PROJECT_SOURCE_DIR}/session")
  target_link_libraries(test-living-apps PRIVATE living-apps)
  zen_add_test(test-copies test_copies.cpp)
  target_include_directories(test-copies PRIVATE "${PROJECT_SOURCE_DIR}/session")
  target_link_libraries(test-copies PRIVATE living-apps)
endif()
