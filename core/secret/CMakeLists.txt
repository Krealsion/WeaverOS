# living-secret: what keeps a secret a secret, asked of the system (secret.hpp).
if(WIN32)
  add_library(living-secret STATIC secret.hpp secret.cpp secret_windows.cpp)
  target_link_libraries(living-secret PRIVATE bcrypt)
else()
  add_library(living-secret STATIC secret.hpp secret.cpp secret_linux.cpp)
endif()
target_include_directories(living-secret PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(living-secret PUBLIC cxx_std_23)
zen_detail_same_runtime(living-secret)

if(PROJECT_IS_TOP_LEVEL AND COMMAND zen_add_test) # a piece's ctest has the piece's own
  zen_add_test(test-living-secret test_secret.cpp)
  target_link_libraries(test-living-secret PRIVATE living-secret)
endif()
