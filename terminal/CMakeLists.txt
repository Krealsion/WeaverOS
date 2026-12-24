# The terminal: the window a person works at (docs/terminal.md).

# What a line means, with no window and no session in it, so that a test reaches all of it.
add_library(terminal-line STATIC aliases.cpp commands.cpp line.cpp)
if(WIN32) # what reaches a session and what runs a program from the terminal ask Windows for it, and have no other half yet
  target_sources(terminal-line PRIVATE link.cpp program.cpp)
endif()
target_link_libraries(terminal-line PUBLIC zengine loom::terminal loom::bridge PRIVATE living-door zengine-warnings)
target_include_directories(terminal-line PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
zen_detail_same_runtime(terminal-line)

# The screen a program sees, with no program and no window in it.
add_library(terminal-cells STATIC cells.cpp keys.cpp)
target_link_libraries(terminal-cells PUBLIC zengine PRIVATE zengine-warnings)
zen_detail_same_runtime(terminal-cells)
zen_add_test(test-cells test_cells.cpp)
target_link_libraries(test-cells PRIVATE terminal-cells)
zen_add_test(test-keys test_keys.cpp)
target_link_libraries(test-keys PRIVATE terminal-cells)

zen_add_test(test-line test_line.cpp)
target_link_libraries(test-line PRIVATE terminal-line living-mail living-store living-log)

# The terminal itself is Windows' alone until its tabs, its hotkey and its door to a session have a half for Linux.
if(NOT WIN32)
  return()
endif()

# The program, with its code in it, as zen_add_game's -ship makes one; its main is its own.
zen_add_test(test-pane test_pane.cpp pane.cpp editor.cpp)
target_link_libraries(test-pane PRIVATE terminal-line terminal-cells)

zen_add_test(test-link test_link.cpp)
target_link_libraries(test-link PRIVATE terminal-line living-door ws2_32)

add_executable(weaveros main.cpp terminal.cpp welcome.cpp pane.cpp program_window.cpp editor.cpp window.cpp errand.cpp chore.cpp again.cpp)
target_link_libraries(weaveros PRIVATE terminal-line terminal-cells weaveros-home zengine-player zengine-warnings user32 shell32 ole32)
zen_detail_same_runtime(weaveros)
zen_detail_utf8_names(weaveros)
weaveros_described(weaveros "WeaverOS")
target_compile_definitions(weaveros PRIVATE "WEAVEROS_VERSION=\"${PROJECT_VERSION}\"")
set_target_properties(weaveros PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/weaveros/$<0:>"
  PDB_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
add_custom_command(TARGET weaveros PRE_LINK VERBATIM
  COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:weaveros>" -P "${CMAKE_CURRENT_SOURCE_DIR}/aside.cmake")
if(MSVC) # a window, and no console behind it
  target_link_options(weaveros PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
endif()
zen_detail_copy_sdl(weaveros)
zen_detail_copy_licences(weaveros)

# Root's window (root_window.cpp). It alone runs with higher rights, so nothing of ours or anybody's is
# loaded into it: its C++ library is in it, and Windows looks for its libraries in System32 and nowhere else.
if(WIN32)
  add_executable(weaveros-root WIN32 root_window.cpp)
  target_link_libraries(weaveros-root PRIVATE zengine-warnings user32 gdi32 advapi32 wtsapi32)
  set_target_properties(weaveros-root PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
    MSVC_RUNTIME_LIBRARY MultiThreaded
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/weaveros/parts/$<0:>"
    PDB_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
  target_compile_definitions(weaveros-root PRIVATE _CRT_SECURE_NO_WARNINGS)
  weaveros_described(weaveros-root "WeaverOS root")
  if(MSVC)
    target_link_options(weaveros-root PRIVATE /DEPENDENTLOADFLAG:0x800 "/MANIFESTUAC:level='asInvoker' uiAccess='false'")
  endif()
  add_dependencies(weaveros weaveros-root)
endif()

# What kit/checks/programs.py runs programs with, as the terminal does.
add_executable(try-program try_program.cpp)
target_link_libraries(try-program PRIVATE terminal-line terminal-cells zengine-warnings)
zen_detail_same_runtime(try-program)
zen_detail_utf8_names(try-program)
