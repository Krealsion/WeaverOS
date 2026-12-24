# living-door: whose program listens where a session's door is said to be, asked of the system (door.hpp).
if(WIN32)
  add_library(living-door STATIC door.hpp door_windows.cpp)
  target_link_libraries(living-door PRIVATE ws2_32 iphlpapi advapi32)
else()
  add_library(living-door STATIC door.hpp door_linux.cpp)
endif()
target_include_directories(living-door PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(living-door PUBLIC cxx_std_23)
zen_detail_same_runtime(living-door)

if(PROJECT_IS_TOP_LEVEL AND COMMAND zen_add_test) # a piece's ctest has the piece's own
  zen_add_test(test-living-door test_door.cpp)
  target_link_libraries(test-living-door PRIVATE living-door)
  if(WIN32)
    target_link_libraries(test-living-door PRIVATE ws2_32 advapi32)
  endif()
endif()
