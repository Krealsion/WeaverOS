# cmake -DFROM=<this repository> -DBUILT=<build folder> -DSESSION=<folder> -DTO=<folder> -DLOOM=<source> -DZENGINE=<source>
#       -DWASMTIME=<as it was built>
#       -DVERSION=<x.y.z> [-DFIRST_STEPS=<first-steps.zip>] [-D<NAME>_COMMIT=<commit>]
#       [-DSDL=<its library, on Linux> -DSDL_SOURCE=<its source>] -P ship.cmake
#
# The folder that is handed out: all that runs, in one place, which works where it is put (docs/handed-out.md),
# and on Windows the same as a .zip beside it. What is made of it for Linux, release/linux/pack.py makes.
file(REMOVE_RECURSE "${TO}")
file(MAKE_DIRECTORY "${TO}/session")
if(SDL)
  file(COPY "${BUILT}/weaveros/weaveros" "${BUILT}/weaveros/parts" "${BUILT}/weaveros/licences" DESTINATION "${TO}")
  file(COPY "${SESSION}/living-session" "${SESSION}/living-core.so" "${SESSION}/weaveros-ask" "${SESSION}/libwasmtime.so" DESTINATION "${TO}/session")
  file(COPY_FILE "${SDL}" "${TO}/session/libSDL3.so.0") # by the name that it is asked for by
  file(CHMOD "${TO}/session/libSDL3.so.0" "${TO}/session/libwasmtime.so" "${TO}/session/living-core.so" FILE_PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
  # Where each looks for what it needs is said within this folder, and names none of where it was built.
  file(RPATH_SET FILE "${TO}/weaveros" NEW_RPATH "$ORIGIN/session")
  file(RPATH_SET FILE "${TO}/session/weaveros-ask" NEW_RPATH "$ORIGIN")
  file(RPATH_SET FILE "${TO}/session/living-session" NEW_RPATH "$ORIGIN")
  foreach(each parts/weaveros-keeper session/living-core.so session/libSDL3.so.0)
    file(RPATH_REMOVE FILE "${TO}/${each}")
  endforeach()
  find_program(strip strip REQUIRED)
  foreach(each weaveros parts/weaveros-keeper session/living-session session/living-core.so session/weaveros-ask session/libSDL3.so.0 session/libwasmtime.so)
    execute_process(COMMAND "${strip}" --strip-unneeded "${TO}/${each}" COMMAND_ERROR_IS_FATAL ANY)
  endforeach()
  file(COPY "${SDL_SOURCE}/LICENSE.txt" DESTINATION "${TO}/licences/third_party/SDL3")
  set(system "Linux")
  set(readme "docs/handed-out-linux.md")
else()
  foreach(each weaveros.exe parts SDL3.dll licences)
    file(COPY "${BUILT}/weaveros/${each}" DESTINATION "${TO}")
  endforeach()
  foreach(each living-session.exe living-core.dll SDL3.dll wasmtime.dll)
    file(COPY "${SESSION}/${each}" DESTINATION "${TO}/session")
  endforeach()
  file(COPY "${FROM}/setup.cmd" DESTINATION "${TO}")
  set(system "Windows")
  set(readme "docs/handed-out.md")
endif()

file(MAKE_DIRECTORY "${TO}/licences/third_party/Wasmtime")
file(COPY "${WASMTIME}/LICENSE" DESTINATION "${TO}/licences/third_party/Wasmtime")

# What an agent comes in with: Python, and nothing of it that is only for trying WeaverOS itself.
file(COPY "${FROM}/kit" DESTINATION "${TO}" PATTERN "checks" EXCLUDE PATTERN "mutate" EXCLUDE PATTERN "__pycache__" EXCLUDE PATTERN "test_*.py" EXCLUDE
     REGEX "/setup/new(\\.py)?$" EXCLUDE) # which makes applications, and takes a clone
file(COPY "${FROM}/prompts" "${BUILT}/loom_python" DESTINATION "${TO}" PATTERN "__pycache__" EXCLUDE)
file(COPY "${FROM}/docs" DESTINATION "${TO}" PATTERN "handed-out.md" EXCLUDE PATTERN "handed-out-linux.md" EXCLUDE PATTERN "pictures" EXCLUDE) # those are the front page's in the repository
file(COPY "${FROM}/AGENTS.md" "${FROM}/LICENSE" "${FROM}/THIRD_PARTY_NOTICES.md" DESTINATION "${TO}")
if(FIRST_STEPS) # the tutorial, as a piece that is taken in like any other; the setup says how
  file(MAKE_DIRECTORY "${TO}/pieces")
  file(COPY_FILE "${FIRST_STEPS}" "${TO}/pieces/first-steps.zip")
endif()
# What `help` shows, and what stands in its practice rooms; not what that was built from.
find_program(python NAMES python3 python)
execute_process(COMMAND "${python}" "${FROM}/help/rooms/garden/zips.py" RESULT_VARIABLE zips OUTPUT_QUIET)
if(NOT zips EQUAL 0)
  message(WARNING "The garden's .zips for help/ could not be made: `python help/rooms/garden/zips.py` says why. Quests that begin with one cannot be done in this folder.")
endif()
file(COPY "${FROM}/help" DESTINATION "${TO}" PATTERN "*.cpp" EXCLUDE PATTERN "*.hpp" EXCLUDE PATTERN "*.py" EXCLUDE PATTERN "CMakeLists.txt" EXCLUDE PATTERN ".git*" EXCLUDE PATTERN "build-*" EXCLUDE PATTERN "__pycache__" EXCLUDE)
file(COPY "${FROM}/applications" DESTINATION "${TO}") # where others are to be had, which the terminal shows (terminal/shelf.cpp)
file(COPY_FILE "${FROM}/${readme}" "${TO}/README.md")

# Where its source is: which the licence asks for, and whoever has the folder may want.
set(source "This is WeaverOS ${VERSION}, for ${system} on x64. Its source, all of it under the AGPL-3.0-only (LICENSE):\n\n")
foreach(each IN ITEMS "WeaverOS|${FROM}" "Zengine|${ZENGINE}" "Loom|${LOOM}")
  string(REPLACE "|" ";" each "${each}")
  list(GET each 0 name)
  list(GET each 1 where)
  string(TOUPPER "${name}" upper)
  set(commit "${${upper}_COMMIT}") # `weaveros.py release` builds what a commit has, in no Git repository, and says which it was
  set(changed "")
  if(NOT commit)
    execute_process(COMMAND git -C "${where}" rev-parse HEAD OUTPUT_VARIABLE commit OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    execute_process(COMMAND git -C "${where}" status --porcelain --untracked-files=no OUTPUT_VARIABLE changed ERROR_QUIET)
  endif()
  if(NOT commit)
    set(commit "(not known)")
  endif()
  if(changed)
    string(APPEND commit "  WITH CHANGES THAT ARE NOT IN IT: this folder is not to be handed out")
    message(WARNING "${name} at ${where} has changes that are not committed")
  endif()
  string(APPEND source "  ${name}\n    https://github.com/Krealsion/${name}\n    commit ${commit}\n\n")
endforeach()
string(APPEND source "Who may see those repositories has it there. All others have it too: weaveros-${VERSION}-source.zip has all of it at these commits,\nand is to be had where this was. What came with the builder's installer has it in the folder `source`.\n\n")
string(APPEND source "What else is in it, and under what licence: THIRD_PARTY_NOTICES.md.\n")
file(WRITE "${TO}/SOURCE.txt" "${source}")

if(SDL)
  message(STATUS "${TO}")
  return()
endif()
cmake_path(GET TO PARENT_PATH beside)
cmake_path(GET TO FILENAME name)
file(REMOVE "${beside}/weaveros-${VERSION}-windows-x64.zip")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "weaveros-${VERSION}-windows-x64.zip" --format=zip "${name}" WORKING_DIRECTORY "${beside}" COMMAND_ERROR_IS_FATAL ANY)
message(STATUS "${TO}, and weaveros-${VERSION}-windows-x64.zip beside it")
