# SDL, which opens the windows. For Windows Zengine carries it. On Linux it is the system's own where that has one, and else
# it is built from its source, which weaveros.json names. What is handed out has always the latter, so that it is the same
# one wherever it runs: -DWEAVEROS_OWN_SDL=ON, as release/linux/fresh_linux.py says it.
option(WEAVEROS_OWN_SDL "On Linux, SDL from its source, also where the system has one" OFF)
if(NOT WIN32)
  if(NOT WEAVEROS_OWN_SDL)
    find_package(SDL3 3.2 QUIET)
  endif()
  if(NOT TARGET SDL3::SDL3 AND NOT PROJECT_IS_TOP_LEVEL)
    # An application's own project. SDL is the session's, which opens its window, so nothing that is built here wants it.
    add_library(SDL3::SDL3 INTERFACE IMPORTED GLOBAL)
  elseif(NOT TARGET SDL3::SDL3)
    enable_language(C)
    weaveros_archive(sdl sdl_source)
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    add_subdirectory("${sdl_source}" sdl EXCLUDE_FROM_ALL)
    # Its version is in its name, and what asks for it asks by that: beside the session as on Windows.
    set(WEAVEROS_SDL_IS_OWN ON)
  endif()
endif()
