# The terminal: the window a person works at (docs/terminal.md).

# What a line means, with no window and no session in it, so that a test reaches all of it.
if(WIN32)
  set(half windows)
else()
  set(half linux)
  set(hold hold_linux.cpp)
endif()
add_library(terminal-line STATIC alias_word.cpp aliases.cpp block.cpp commands.cpp desk_door.cpp desk_door_${half}.cpp for_a_shell.cpp line.cpp link.cpp on_path.cpp outside_${half}.cpp plainly.cpp room_same.cpp looks.cpp signal_${half}.cpp program_${half}.cpp shell_says.cpp shows.cpp things.cpp ${hold})
target_link_libraries(terminal-line PUBLIC zengine loom::terminal loom::bridge living-options PRIVATE living-door zengine-warnings)
target_include_directories(terminal-line PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
if(WIN32)
  target_link_libraries(terminal-line PRIVATE advapi32)
endif()
zen_detail_same_runtime(terminal-line)

# The screen a program sees, with no program and no window in it; and how the window looks.
include("${PROJECT_SOURCE_DIR}/cmake/themes_came_with.cmake")
weaveros_themes("${CMAKE_CURRENT_BINARY_DIR}/themes_came_with.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/themes" dark light contrast ember slate night dark-before)
add_library(terminal-cells STATIC actions.cpp arrangement.cpp cells.cpp help_book.cpp keys.cpp letter_look.cpp live_value.cpp look.cpp outbox.cpp outbox_watch.cpp snap.cpp steps.cpp themes.cpp windows.cpp written.cpp "${CMAKE_CURRENT_BINARY_DIR}/themes_came_with.cpp")
target_link_libraries(terminal-cells PUBLIC zengine terminal-line living-theme PRIVATE zengine-warnings)
zen_detail_same_runtime(terminal-cells)
zen_add_test(test-cells test_cells.cpp)
target_link_libraries(test-cells PRIVATE terminal-cells)
zen_add_test(test-undo test_undo.cpp)
zen_add_test(test-arrangement test_arrangement.cpp)
target_link_libraries(test-arrangement PRIVATE terminal-cells)
zen_add_test(test-look test_look.cpp)
target_link_libraries(test-look PRIVATE terminal-cells)
zen_add_test(test-outbox test_outbox.cpp)
target_link_libraries(test-outbox PRIVATE terminal-cells)
zen_add_test(test-snap test_snap.cpp)
target_link_libraries(test-snap PRIVATE terminal-cells)
zen_add_test(test-open-things test_open_things.cpp)
zen_add_test(test-steps test_steps.cpp)
target_link_libraries(test-steps PRIVATE terminal-cells)
zen_add_test(test-actions test_actions.cpp)
target_link_libraries(test-actions PRIVATE terminal-cells)
zen_add_test(test-help test_help.cpp)
target_link_libraries(test-help PRIVATE terminal-cells)
zen_add_test(test-live-value test_live_value.cpp)
target_link_libraries(test-live-value PRIVATE terminal-cells)
zen_add_test(test-keys test_keys.cpp)
target_link_libraries(test-keys PRIVATE terminal-cells)
zen_add_test(test-windows test_windows.cpp)
target_link_libraries(test-windows PRIVATE terminal-cells)
zen_add_test(test-outbox-watch test_outbox_watch.cpp)
target_link_libraries(test-outbox-watch PRIVATE terminal-cells)

zen_add_test(test-desk-door test_desk_door.cpp)
target_link_libraries(test-desk-door PRIVATE terminal-line)

zen_add_test(test-alias test_alias.cpp)
target_link_libraries(test-alias PRIVATE terminal-line)
zen_add_test(test-for-a-shell test_for_a_shell.cpp)
target_link_libraries(test-for-a-shell PRIVATE terminal-line)
zen_add_test(test-block test_block.cpp)
target_link_libraries(test-block PRIVATE terminal-line)
zen_add_test(test-things test_things.cpp)
target_link_libraries(test-things PRIVATE terminal-line)
zen_add_test(test-shows test_shows.cpp)
target_link_libraries(test-shows PRIVATE terminal-line terminal-cells)
zen_add_test(test-letter-look test_letter_look.cpp)
target_link_libraries(test-letter-look PRIVATE terminal-line terminal-cells)
zen_add_test(test-line test_line.cpp)
target_link_libraries(test-line PRIVATE terminal-line living-mail living-store living-log)

if(NOT WIN32)
  zen_add_test(test-program test_program_linux.cpp)
  target_link_libraries(test-program PRIVATE terminal-line living-door)
endif()

# The program, with its code in it, as zen_add_game's -ship makes one; its main is its own.
zen_add_test(test-pane test_pane.cpp pane.cpp editor.cpp pointing.cpp)
target_link_libraries(test-pane PRIVATE terminal-line terminal-cells)

if(WIN32)
  zen_add_test(test-link test_link.cpp)
  target_link_libraries(test-link PRIVATE terminal-line living-door ws2_32)
endif()

add_executable(weaveros main.cpp terminal.cpp bar.cpp bar_view.cpp title.cpp clicks.cpp pointing.cpp face.cpp show_place.cpp live_place.cpp hands.cpp hands_view.cpp beside.cpp own_window.cpp over_desk.cpp help_place.cpp otherwise.cpp place_view.cpp recolour.cpp welcome.cpp shelf.cpp pane.cpp program_window.cpp editor.cpp window.cpp window_${half}.cpp layers_${half}.cpp errand_${half}.cpp chore.cpp again.cpp again_${half}.cpp room.cpp room_within.cpp room_git.cpp room_fence_${half}.cpp)
target_link_libraries(weaveros PRIVATE terminal-line terminal-cells weaveros-home living-places zengine-player zengine-warnings)
if(WIN32)
  target_link_libraries(weaveros PRIVATE user32 shell32 ole32 netapi32 advapi32 userenv shcore dwmapi)
else()
  target_link_options(weaveros PRIVATE "LINKER:-rpath,$ORIGIN:$ORIGIN/session:$ORIGIN/../session" "LINKER:--as-needed" "LINKER:--gc-sections")
endif()
zen_detail_same_runtime(weaveros)
zen_detail_utf8_names(weaveros)
weaveros_described(weaveros "WeaverOS")
target_compile_definitions(weaveros PRIVATE "WEAVEROS_VERSION=\"${PROJECT_VERSION}\"")
set_target_properties(weaveros PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/weaveros/$<0:>"
  PDB_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
if(WIN32) # one that runs cannot be written over there
  add_custom_command(TARGET weaveros PRE_LINK VERBATIM
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:weaveros>" -P "${CMAKE_CURRENT_SOURCE_DIR}/aside.cmake")
endif()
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
