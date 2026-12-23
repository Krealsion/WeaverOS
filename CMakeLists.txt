# WeaverOS: one Loom session kept up, that people and agents build on together.
#
#   cmake -S . -B build
#   cmake --build build --config Release --parallel
#
# session/  the session's program: a launcher, and the core it runs
# core/     small libraries the session is made of, which a piece may use too
# kit/      what a guest reaches the session with, and what keeps it up (Python, nothing to build)
cmake_minimum_required(VERSION 4.2) # the first that knows Visual Studio 2026
project(weaveros VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
enable_testing() # each library's cases, run with ctest from the build folder

include(cmake/sources.cmake)
weaveros_source(loom loom_source)
weaveros_source(zengine zengine_source)
# Zengine is built with the Loom above, not with the one it would fetch.
set(ZENGINE_LOOM_DIR "${loom_source}" CACHE PATH "Where Loom's source is" FORCE)
add_subdirectory("${zengine_source}" zengine EXCLUDE_FROM_ALL)

foreach(part held home store mail log)
  add_subdirectory(core/${part})
endforeach()
include(cmake/LivingPiece.cmake)
if(PROJECT_IS_TOP_LEVEL) # a piece's own project takes what is above, and builds no session
  add_subdirectory(session)
  add_subdirectory(terminal)
  add_subdirectory(kit/checks)
  # What the kit's programs need to find: Loom's Python client, and what was built.
  file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/where-$<CONFIG>.json" CONTENT
"{
  \"loom_python\": \"${loom_source}/python\",
  \"session\": \"$<TARGET_FILE_DIR:living-session>\",
  \"checks\": \"$<TARGET_FILE_DIR:check-piece>\"
}
")
endif()
