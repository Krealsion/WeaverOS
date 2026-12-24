# living-store: the storage broker's spaces on disk (space.hpp), and its shapes and a piece's
# client (store.hpp). The broker itself is the session's (session/store.cpp). On Zengine, for the
# shapes.
add_library(living-store STATIC space.cpp space.hpp store.hpp)
target_include_directories(living-store PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(living-store PUBLIC zengine PRIVATE living-home)
if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(living-store)
endif()

if(PROJECT_IS_TOP_LEVEL AND COMMAND zen_add_test) # a piece's ctest has the piece's own
  zen_add_test(test-living-store test_store.cpp)
  target_link_libraries(test-living-store PRIVATE living-store)
endif()
