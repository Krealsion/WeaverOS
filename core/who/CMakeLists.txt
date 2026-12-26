# living-who: who may say what to the session, as one table (who.hpp). It knows no session and no message, only their names.
add_library(living-who INTERFACE)
target_include_directories(living-who INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(living-who INTERFACE cxx_std_23)

if(PROJECT_IS_TOP_LEVEL AND COMMAND zen_add_test) # a piece's ctest has the piece's own
  zen_add_test(test-living-who test_who.cpp)
  target_link_libraries(test-living-who PRIVATE living-who)
endif()
