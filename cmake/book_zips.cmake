# The garden as a friend sends it, for the quests and the entries of help that begin with a .zip: made of what lies in
# help/rooms/garden, both by the build and as WeaverOS is packed. cmake -DFROM=<WeaverOS' folder> -P book_zips.cmake
find_program(python NAMES python3 python)
execute_process(COMMAND "${python}" "${FROM}/help/rooms/garden/zips.py" RESULT_VARIABLE zips OUTPUT_QUIET)
if(NOT zips EQUAL 0)
  message(WARNING "The garden's .zips for help/ could not be made: `python help/rooms/garden/zips.py` says why. Quests that begin with one cannot be done in this folder.")
endif()
