# The living session, and the vocabulary a guest's own host boots to speak with it.
#
# living-session.exe is the launcher, with no Loom in it; living-core.dll is the session and its
# Loom, which a running session can hand everything to a new build of (core_api.h).

add_library(living-core SHARED core.cpp core_api.h session.cpp desk.cpp pieces.cpp store.cpp mail.cpp
            turns.cpp stand_ins.cpp speech.cpp gate.cpp gate.hpp boxed.cpp root.cpp root.hpp root_pipe.hpp decide.cpp system.hpp logs.cpp holds.cpp apps.cpp get.cpp move.cpp live.cpp settings.cpp texts.cpp watched.cpp aside.cpp unkept.cpp standing.cpp inside.cpp inside.hpp small.hpp pace.hpp held_by_hand.hpp session.hpp living.hpp weaves.hpp approvals.cpp first_look.cpp trust.cpp
            asker.cpp approvals.hpp)
target_link_libraries(living-core PRIVATE zengine-player living-held living-store living-mail living-log living-apps living-places
                      living-home living-options living-app-options living-secret living-door living-theme living-who loom::bridge loom::host-policy loom::console terminal-line
                      zengine-warnings)
# What is asked of the system has a half for each: the person's dialog, the way into root, and the rest.
if(WIN32)
  target_sources(living-core PRIVATE dialog_windows.cpp root_pipe_windows.cpp system_windows.cpp held_by_hand_windows.cpp)
  target_link_libraries(living-core PRIVATE user32 shell32 ws2_32 advapi32)
else()
  target_sources(living-core PRIVATE dialog_linux.cpp root_pipe_linux.cpp system_linux.cpp held_by_hand_linux.cpp)
  # It is unloaded when a new core takes over, and its own names must not be the next one's: as for a weave.
  set_target_properties(living-core PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
  loom_weave_build_contract(living-core)
  target_link_options(living-core PRIVATE "LINKER:--exclude-libs,ALL")
endif()
zen_detail_same_runtime(living-core)
weaveros_often(living-core)
target_compile_definitions(living-core PRIVATE "WEAVEROS_VERSION=\"${PROJECT_VERSION}\"")
if(MSVC) # getenv is asked on one thread, at the start
  target_compile_definitions(living-core PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

add_executable(living-session main.cpp core_api.h launch.hpp names.hpp small.hpp)
target_link_libraries(living-session PRIVATE living-home living-secret zengine-warnings)
if(WIN32)
  target_sources(living-session PRIVATE launch_windows.cpp)
else()
  target_sources(living-session PRIVATE launch_linux.cpp)
  # What it asks for by name is looked for beside it first, and so is what a core asks for, wherever that core lies:
  # the older of the two ways to say it holds for all that this program loads.
  target_link_options(living-session PRIVATE "LINKER:--disable-new-dtags,-rpath,$ORIGIN")
  target_link_libraries(living-session PRIVATE ${CMAKE_DL_LIBS})
endif()
add_dependencies(living-session living-core)
zen_detail_same_runtime(living-session)
zen_detail_copy_sdl(living-session)
# What runs a module: on Windows opened with the first one that is loaded, on Linux with the first core.
if(MSVC)
  set(wasmtime "${LOOM_WASMTIME_DIR}/lib/wasmtime.dll")
else()
  set(wasmtime "${LOOM_WASMTIME_DIR}/lib/libwasmtime.so")
endif()
add_custom_command(TARGET living-session POST_BUILD VERBATIM
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${wasmtime}" "$<TARGET_FILE_DIR:living-session>")
zen_detail_utf8_names(living-session) # a home may be under any name
weaveros_described(living-session "WeaverOS: the session")
# The core beside the launcher, where it looks first.
add_custom_command(TARGET living-session POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:living-core> $<TARGET_FILE_DIR:living-session>)

zen_add_test(test-dialog test_dialog.cpp)
zen_add_test(test-pace test_pace.cpp)
zen_add_test(test-inside test_inside.cpp inside.cpp)
target_link_libraries(test-inside PRIVATE loom::host-policy living-home)

if(WIN32)
  zen_add_test(test-held-by-hand test_held_by_hand.cpp held_by_hand_windows.cpp)
  target_link_libraries(test-held-by-hand PRIVATE SDL3::SDL3 user32)
  zen_detail_copy_sdl(test-held-by-hand)
  zen_add_test(test-root-pipe test_root_pipe.cpp root_pipe_windows.cpp)
  target_link_libraries(test-root-pipe PRIVATE living-secret advapi32)
endif()
