# cmake -DPROGRAM=<weaveros.exe> -P aside.cmake: before it is linked again. Windows lets nobody write over a
# program that runs, but it may be given another place: so a terminal that is open goes on as it was, and a new
# one is built where it was. The one before goes into `aside`, beside the folder and not in it: there is one
# program to open, however often it is built. What no longer runs of those in `aside` is deleted.
cmake_path(GET PROGRAM PARENT_PATH folder)
cmake_path(GET folder PARENT_PATH aside)
cmake_path(APPEND aside "aside")
cmake_path(GET PROGRAM STEM LAST_ONLY name)
file(GLOB before "${aside}/${name}-*.exe")
foreach(each IN LISTS before ITEMS "${PROGRAM}")
  execute_process(COMMAND "${CMAKE_COMMAND}" -E rm -f "${each}" OUTPUT_QUIET ERROR_QUIET) # one that runs stays
endforeach()
if(EXISTS "${PROGRAM}")
  string(TIMESTAMP now "%Y%m%d-%H%M%S")
  file(MAKE_DIRECTORY "${aside}")
  file(RENAME "${PROGRAM}" "${aside}/${name}-${now}.exe" RESULT wrong)
  if(wrong)
    message(STATUS "${PROGRAM} could not be put aside: ${wrong}")
  endif()
endif()
