# living-theme: colours, sizes and words found by name in a theme (theme.hpp), written in any of the colour standards of
# colour.hpp. It opens no file and draws nothing: terminal/look.hpp makes the terminal's look of it.
add_library(living-theme STATIC theme.cpp theme.hpp colour.cpp colour.hpp)
target_include_directories(living-theme PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(living-theme PUBLIC zengine)
if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(living-theme)
endif()

if(PROJECT_IS_TOP_LEVEL) # a piece's ctest has the piece's own
  foreach(each theme colour)
    add_executable(test-living-${each} test_${each}.cpp)
    target_link_libraries(test-living-${each} PRIVATE living-theme)
    zen_detail_same_runtime(test-living-${each})
    add_test(NAME living-${each} COMMAND test-living-${each})
  endforeach()
endif()
