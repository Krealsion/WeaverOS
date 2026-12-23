# cmake -DPROGRAM=<weaveros.exe> -P aside.cmake: before it is linked again. Windows lets nobody write over a
# program that runs, but it may be given another name: so a terminal that is open goes on as it was, a new
# one is built beside it, and what no longer runs of the ones before is deleted.
cmake_path(GET PROGRAM PARENT_PATH folder)
cmake_path(GET PROGRAM STEM LAST_ONLY name)
file(GLOB before "${folder}/${name}.before-*.exe")
foreach(each IN LISTS before ITEMS "${PROGRAM}")
  execute_process(COMMAND "${CMAKE_COMMAND}" -E rm -f "${each}" OUTPUT_QUIET ERROR_QUIET) # one that runs stays
endforeach()
if(EXISTS "${PROGRAM}")
  string(TIMESTAMP now "%Y%m%d-%H%M%S")
  file(RENAME "${PROGRAM}" "${folder}/${name}.before-${now}.exe" RESULT wrong)
  if(wrong)
    message(STATUS "${PROGRAM} could not be put aside: ${wrong}")
  endif()
endif()
