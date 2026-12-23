# The terminal: the window a person works at (docs/terminal.md).

# What a line means, with no window and no session in it, so that a test reaches all of it.
add_library(terminal-line STATIC aliases.cpp commands.cpp line.cpp link.cpp program.cpp)
target_link_libraries(terminal-line PUBLIC zengine loom::terminal loom::bridge PRIVATE zengine-warnings)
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

# The program, with its code in it, as zen_add_game's -ship makes one; its main is its own.
zen_add_test(test-pane test_pane.cpp pane.cpp editor.cpp)
target_link_libraries(test-pane PRIVATE terminal-line terminal-cells)

add_executable(weaveros main.cpp terminal.cpp welcome.cpp pane.cpp program_window.cpp editor.cpp window.cpp errand.cpp)
target_link_libraries(weaveros PRIVATE terminal-line terminal-cells zengine-player zengine-warnings user32)
target_compile_definitions(weaveros PRIVATE "WEAVEROS_SOURCE=\"${CMAKE_SOURCE_DIR}\"")
zen_detail_same_runtime(weaveros)
zen_detail_utf8_names(weaveros)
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

# What kit/checks/programs.py runs programs with, as the terminal does.
add_executable(try-program try_program.cpp)
target_link_libraries(try-program PRIVATE terminal-line terminal-cells zengine-warnings)
zen_detail_same_runtime(try-program)
zen_detail_utf8_names(try-program)
