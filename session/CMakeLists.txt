# The living session, and the vocabulary a guest's own host boots to speak with it.
#
# living-session.exe is the launcher, with no Loom in it; living-core.dll is the session and its
# Loom, which a running session can hand everything to a new build of (core_api.h).

add_library(living-core SHARED core.cpp core_api.h session.cpp store.cpp mail.cpp
            turns.cpp stand_ins.cpp speech.cpp boxed.cpp root.cpp root.hpp root_pipe.cpp root_pipe.hpp decide.cpp port.cpp logs.cpp holds.cpp apps.cpp small.hpp session.hpp living.hpp weaves.hpp approvals.cpp
            asker.cpp approvals.hpp)
target_link_libraries(living-core PRIVATE zengine-player living-held living-store living-mail living-log living-apps
                      loom::bridge loom::host-policy loom::console terminal-line
                      zengine-warnings)
# The person's dialog (asker.cpp): a task dialog, its notification beside the clock.
target_link_libraries(living-core PRIVATE user32 shell32 iphlpapi ws2_32 bcrypt advapi32)
zen_detail_same_runtime(living-core)
if(MSVC) # getenv is asked on one thread, at the start
  target_compile_definitions(living-core PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

add_executable(living-session main.cpp core_api.h)
target_link_libraries(living-session PRIVATE zengine-warnings)
add_dependencies(living-session living-core)
zen_detail_same_runtime(living-session)
zen_detail_copy_sdl(living-session)
if(MSVC) # what runs a module, opened with the first one that is loaded
  add_custom_command(TARGET living-session POST_BUILD VERBATIM
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${LOOM_WASMTIME_DIR}/lib/wasmtime.dll" "$<TARGET_FILE_DIR:living-session>")
endif()
zen_detail_utf8_names(living-session) # a home may be under any name
weaveros_described(living-session "WeaverOS: the session")
# The core beside the launcher, where it looks first.
add_custom_command(TARGET living-session POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:living-core> $<TARGET_FILE_DIR:living-session>)

zen_add_test(test-dialog test_dialog.cpp)

zen_add_test(test-root-pipe test_root_pipe.cpp root_pipe.cpp)
target_link_libraries(test-root-pipe PRIVATE advapi32 bcrypt)
