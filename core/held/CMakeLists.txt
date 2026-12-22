# living-held: a weave's state put down on disk and picked up again (held.hpp). Needs Loom's
# targets, so it is added after Loom.
add_library(living-held STATIC held.cpp)
target_include_directories(living-held PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(living-held PUBLIC loom::core loom::switchboard)
target_compile_features(living-held PUBLIC cxx_std_23)

add_executable(test-living-held test_held.cpp)
target_link_libraries(test-living-held PRIVATE living-held)
if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(living-held test-living-held)
endif()
add_test(NAME living-held COMMAND test-living-held)
