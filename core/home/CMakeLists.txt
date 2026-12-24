# living-home: which session's home a piece runs in, and the session's own copy of a file (home.hpp); and one file put in
# another's place (replace.hpp).
add_library(living-home STATIC home.cpp)
target_include_directories(living-home PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(living-home PUBLIC cxx_std_23)

if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(living-home)
endif()

if(PROJECT_IS_TOP_LEVEL) # and not in the project of a piece, whose ctest would name a program that nobody builds there
  add_executable(test-living-home test_home.cpp)
  target_link_libraries(test-living-home PRIVATE living-home)
  if(COMMAND zen_detail_same_runtime)
    zen_detail_same_runtime(test-living-home)
  endif()
  add_test(NAME living-home COMMAND test-living-home)
endif()
