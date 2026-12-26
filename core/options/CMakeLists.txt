# living-options: what the person set in their config.txt, and what counts where they said nothing (options.hpp). The
# options themselves are in kit/options.json, which is made into a table here as it is configured.
set(options_from "${PROJECT_SOURCE_DIR}/kit/options.json")
set(options_to "${CMAKE_CURRENT_BINARY_DIR}/made/options_list.hpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${options_from}")
execute_process(COMMAND "${CMAKE_COMMAND}" "-DFROM=${options_from}" "-DTO=${options_to}" -P "${PROJECT_SOURCE_DIR}/cmake/options_list.cmake" COMMAND_ERROR_IS_FATAL ANY)

add_library(living-options STATIC options.cpp options.hpp)
target_include_directories(living-options PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/made")
target_compile_features(living-options PUBLIC cxx_std_23)
if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(living-options)
endif()

# An application's own options.json, read by the same.
if(TARGET zengine)
  add_library(living-app-options STATIC app_options.cpp app_options.hpp)
  target_link_libraries(living-app-options PUBLIC living-options PRIVATE zengine)
  target_include_directories(living-app-options PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
  if(COMMAND zen_detail_same_runtime)
    zen_detail_same_runtime(living-app-options)
  endif()
endif()

if(PROJECT_IS_TOP_LEVEL AND COMMAND zen_add_test) # a piece's ctest has the piece's own
  zen_add_test(test-living-options test_options.cpp)
  target_link_libraries(test-living-options PRIVATE living-options living-app-options)
  set(garden "${PROJECT_SOURCE_DIR}/kit/checks/settled/assets/options.json")
  zen_add_test(test-app-options test_app_options.cpp)
  target_link_libraries(test-app-options PRIVATE living-app-options)
  target_compile_definitions(test-app-options PRIVATE "GARDEN=\"${garden}\"")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${garden}" "${PROJECT_SOURCE_DIR}/cmake/piece_settings.cmake")
  foreach(firm 0 1)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DFROM=${garden}" "-DTO=${CMAKE_CURRENT_BINARY_DIR}/settings-${firm}/settings.hpp" "-DFIRM=${firm}" -P "${PROJECT_SOURCE_DIR}/cmake/piece_settings.cmake" COMMAND_ERROR_IS_FATAL ANY)
    zen_add_test(test-settings-${firm} test_settings.cpp)
    target_include_directories(test-settings-${firm} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/settings-${firm}")
    target_compile_definitions(test-settings-${firm} PRIVATE FIRM=${firm})
  endforeach()
  # What it makes of a file, for kit/checks/options.py, which holds it against kit/options.py.
  add_executable(say-options say_options.cpp)
  target_link_libraries(say-options PRIVATE living-options living-app-options)
  zen_detail_same_runtime(say-options)
  zen_detail_utf8_names(say-options)
endif()
