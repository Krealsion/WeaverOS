# WeaverOS: one Loom session kept up, that people and agents build on together.
#
#   cmake -S . -B build
#   cmake --build build --config Release --parallel
#
# session/  the session's program: a launcher, and the core it runs
# keeper/   what keeps it up, and looks after its home
# core/     small libraries the session is made of, which a piece may use too
# kit/      what a guest reaches the session with, and what keeps it up (Python, nothing to build)
cmake_minimum_required(VERSION 3.28...4.2) # what Ubuntu 24.04 has
if(CMAKE_HOST_WIN32 AND CMAKE_VERSION VERSION_LESS 4.2)
  message(FATAL_ERROR "On Windows this takes CMake 4.2 or newer, the first that knows Visual Studio 2026, and here is ${CMAKE_VERSION}.")
endif()
project(weaveros VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Nothing here is a C++ module, and to look for them each file would be read once more before it is compiled. Nor is anything in an
# application that stands on this; one that has some says `set(CMAKE_CXX_SCAN_FOR_MODULES ON)`.
if(NOT DEFINED CMAKE_CXX_SCAN_FOR_MODULES)
  set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
  if(NOT PROJECT_IS_TOP_LEVEL)
    set(CMAKE_CXX_SCAN_FOR_MODULES OFF PARENT_SCOPE)
  endif()
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON) # the session is a library, and all it is made of goes into it
option(WEAVEROS_REPEATABLE "The same source gives the same programs, byte for byte: with no time in them, and no name of who built them" OFF)
if(WEAVEROS_REPEATABLE AND MSVC)
  add_compile_options(/Brepro)
  add_link_options(/Brepro "/PDBALTPATH:%_PDB%")
endif()
enable_testing() # each library's cases, run with ctest from the build folder

include(cmake/sources.cmake)
weaveros_source(loom loom_source)
weaveros_source(zengine zengine_source)
# A piece that is a WebAssembly module runs in Loom's box, which Wasmtime is: it reaches its window and what it
# is let say, and no file, no network and no program.
if(LIVING_BOX_ALONE) # box.toolchain.cmake: nothing here is for this system, so what runs a box and opens windows is not wanted
  set(LOOM_ENABLE_WASM OFF CACHE BOOL "" FORCE)
  if(NOT TARGET SDL3::SDL3)
    add_library(SDL3::SDL3 INTERFACE IMPORTED GLOBAL)
  endif()
else()
  weaveros_archive(wasmtime wasmtime_folder)
  set(LOOM_ENABLE_WASM ON CACHE BOOL "" FORCE)
endif()
set(LOOM_WASMTIME_SHARED ON CACHE BOOL "" FORCE) # beside the session, as on Windows, so that a core can be unloaded
set(LOOM_WASMTIME_DIR "${wasmtime_folder}" CACHE PATH "Where Wasmtime is, as it was built" FORCE)
if(NOT LIVING_BOX_ALONE)
  include(cmake/sdl.cmake)
endif()
# Zengine is built with the Loom above, not with the one it would fetch.
set(ZENGINE_LOOM_DIR "${loom_source}" CACHE PATH "Where Loom's source is" FORCE)
add_subdirectory("${zengine_source}" zengine EXCLUDE_FROM_ALL)
if(ZENGINE_ASAN) # -DZENGINE_ASAN=ON: ctest then finds what reads memory that is not its own, here too
  zen_check_memory()
endif()

if(NOT LIVING_BOX_ALONE)
  foreach(part secret door held home options store mail log apps fetch places theme who)
    add_subdirectory(core/${part})
  endforeach()
endif()
set_property(GLOBAL PROPERTY LIVING_LOOM_DIR "${loom_source}")
include(cmake/LivingPiece.cmake)
include(cmake/chain.cmake)
foreach(each loom zengine) # what every application has from WeaverOS, whatever else it stands on
  file(READ weaveros.json said) # its commit, for a source that came without its history
  string(JSON ref ERROR_VARIABLE none GET "${said}" ${each} ref)
  weaveros_brings(${each} "${${each}_source}" "${ref}")
endforeach()
# What Windows says a program is, and its version.
function(weaveros_described target described)
  if(WIN32)
    set(icon "${PROJECT_SOURCE_DIR}/release/windows/weaveros.ico")
    configure_file("${PROJECT_SOURCE_DIR}/cmake/version.rc.in" "${CMAKE_CURRENT_BINARY_DIR}/${target}.rc" @ONLY)
    target_sources(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/${target}.rc")
  endif()
endfunction()
include(cmake/often.cmake)
if(PROJECT_IS_TOP_LEVEL) # a piece's own project takes what is above, and builds no session
  add_subdirectory(keeper)
  add_subdirectory(session)
  if(NOT WIN32)
    add_subdirectory(ask)
  endif()
  add_subdirectory(terminal)
  add_subdirectory(kit/checks)
  # Loom's Python client beside what is built: an agent of another Windows account may read this clone, and
  # not the folder Loom comes from.
  add_custom_target(loom-python ALL COMMENT ""
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${loom_source}/python/loom_session" "${CMAKE_BINARY_DIR}/loom_python/loom_session" VERBATIM)
  add_dependencies(living-session loom-python)
  add_custom_target(help-zips ALL COMMENT "" COMMAND "${CMAKE_COMMAND}" "-DFROM=${CMAKE_CURRENT_SOURCE_DIR}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/book_zips.cmake" VERBATIM)
  if(WIN32 OR WEAVEROS_SDL_IS_OWN)
    # The folder that is handed out (docs/handed-out.md): cmake --build build --config Release --target weaveros-ship
    # On Linux it carries its own SDL, so it is made in a build of -DWEAVEROS_OWN_SDL=ON (release/linux/fresh_linux.py).
    set(WEAVEROS_FIRST_STEPS "" CACHE FILEPATH "The tutorial as a .zip, to be handed out with it; empty: without")
    foreach(each WEAVEROS ZENGINE LOOM)
      set(${each}_COMMIT "" CACHE STRING "Which commit its source is of, where that is no Git repository; empty: Git is asked")
    endforeach()
    add_custom_target(weaveros-ship VERBATIM COMMENT ""
      COMMAND "${CMAKE_COMMAND}" "-DFROM=${CMAKE_SOURCE_DIR}" "-DBUILT=${CMAKE_BINARY_DIR}" "-DSESSION=$<TARGET_FILE_DIR:living-session>"
              "-DTO=${CMAKE_BINARY_DIR}/ship/weaveros" "-DLOOM=${loom_source}" "-DZENGINE=${zengine_source}" "-DWASMTIME=${LOOM_WASMTIME_DIR}" "-DVERSION=${PROJECT_VERSION}" "-DWEAVEROS_COMMIT=${WEAVEROS_COMMIT}" "-DZENGINE_COMMIT=${ZENGINE_COMMIT}" "-DLOOM_COMMIT=${LOOM_COMMIT}" "-DFIRST_STEPS=${WEAVEROS_FIRST_STEPS}"
              "-DSDL=$<$<NOT:$<BOOL:${WIN32}>>:$<TARGET_FILE:SDL3::SDL3>>" "-DSDL_SOURCE=${sdl_source}"
              -P "${CMAKE_SOURCE_DIR}/cmake/ship.cmake")
    add_dependencies(weaveros-ship weaveros weaveros-keeper living-session loom-python)
  endif()
  # What the kit's programs need to find: that client, and what was built.
  file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/where-$<CONFIG>.json" CONTENT
"{
  \"source\": \"${CMAKE_SOURCE_DIR}\",
  \"loom\": \"${loom_source}\",
  \"zengine\": \"${zengine_source}\",
  \"loom_python\": \"${CMAKE_BINARY_DIR}/loom_python\",
  \"session\": \"$<TARGET_FILE_DIR:living-session>\",
  \"keeper\": \"$<TARGET_FILE:weaveros-keeper>\",
  \"checks\": \"$<TARGET_FILE_DIR:check-piece>\",
  \"mail_listener\": \"$<TARGET_FILE:mail-listener>\"
}
")
endif()
