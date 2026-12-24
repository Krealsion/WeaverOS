# living-log: the session's logs on disk (book.cpp) and their shapes (log.hpp). The weave that answers
# for them is the session's (session/logs.cpp). On Zengine, for the shapes.
add_library(living-log STATIC book.cpp log.hpp)
target_include_directories(living-log PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(living-log PUBLIC zengine)
if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(living-log)
endif()

if(PROJECT_IS_TOP_LEVEL AND COMMAND zen_add_test) # a piece's ctest has the piece's own
  zen_add_test(test-living-log test_log.cpp)
  target_link_libraries(test-living-log PRIVATE living-log)
endif()
