# living-fetch: one question to one address of the web, by what the system has for it (fetch.hpp).
add_library(living-fetch STATIC fetch.hpp fetch.cpp)
if(WIN32)
  target_sources(living-fetch PRIVATE fetch_windows.cpp)
  target_link_libraries(living-fetch PRIVATE winhttp)
else()
  target_sources(living-fetch PRIVATE fetch_linux.cpp) # libcurl is opened when it is asked, and wanted for nothing else
  target_link_libraries(living-fetch PRIVATE ${CMAKE_DL_LIBS})
endif()
target_include_directories(living-fetch PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(living-fetch PUBLIC cxx_std_23)
if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(living-fetch)
endif()

if(PROJECT_IS_TOP_LEVEL) # what kit/checks/places.py asks with, as the session does
  add_executable(try-fetch try_fetch.cpp)
  target_link_libraries(try-fetch PRIVATE living-fetch)
  zen_detail_same_runtime(try-fetch)
endif()
