# One built piece as it is handed to somebody (LivingPiece.cmake): a folder with its library, its assets and
# what it is licensed under, in a .zip that `take` in the terminal puts in.
set(folder "${TO}/${NAME}")
file(REMOVE_RECURSE "${folder}")
file(REMOVE "${TO}/${NAME}.zip")
file(MAKE_DIRECTORY "${folder}")
if(LIBRARY)
  get_filename_component(ending "${LIBRARY}" LAST_EXT) # .dll or .so
  file(COPY_FILE "${LIBRARY}" "${folder}/${NAME}${ending}")
endif()
if(MODULE)
  file(COPY_FILE "${MODULE}" "${folder}/${NAME}.wasm")
endif()
if(IS_DIRECTORY "${ASSETS}")
  file(COPY "${ASSETS}/" DESTINATION "${folder}/assets")
endif()
file(COPY "${LICENCES}/LICENSE" "${LICENCES}/THIRD_PARTY_NOTICES.md" DESTINATION "${folder}/licences")
# Zengine's font is built into every piece, and its licence wants to come along. It stands where the notices say it does.
file(COPY "${LICENCES}/third_party/Basic/OFL.txt" DESTINATION "${folder}/licences/third_party/Basic")
if(MODULE) # and the C and C++ libraries that the box's compiler links into it; the sdk itself brings no word of theirs
  file(COPY "${CMAKE_CURRENT_LIST_DIR}/box_licences.txt" DESTINATION "${folder}/licences")
endif()
# What the session reads of it (core/apps/folder.cpp).
set(says "{}")
foreach(key NAME ITS_VERSION ABOUT SOURCE VERSION)
  string(REGEX REPLACE "([\\\"])" "\\\\\\1" value "${${key}}")
  string(REPLACE "\n" " " value "${value}")
  string(REPLACE "ITS_VERSION" "version" name "${key}")
  string(REGEX REPLACE "^VERSION$" "weaveros" name "${name}")
  string(TOLOWER "${name}" name)
  string(JSON says SET "${says}" "${name}" "\"${value}\"")
endforeach()
file(WRITE "${folder}/piece.json" "${says}\n")
if(NOT SOURCE)
  set(SOURCE "(not said: ask whoever gave you this. The licence below entitles you to it)")
  message(WARNING "${NAME}: SOURCE in living_add_piece says where its source is, which whoever gets this .zip may ask for")
endif()
set(called "")
if(ITS_VERSION)
  set(called " ${ITS_VERSION}")
endif()
if(MODULE)
  set(WARNS "It is boxed: it has a window and what it keeps, and can read none of your files,
reach no network and start no program.")
  if(LIBRARY)
    string(APPEND WARNS " It brings a build without a box as well, which can do whatever you can: that
one runs only once you say `trust ${NAME}`, and yes.")
  endif()
else()
  set(WARNS "It is a program: it can do on your PC whatever you can, so take one only
from somebody you trust.")
endif()
file(WRITE "${folder}/README.txt" "${NAME}${called}, a piece for WeaverOS ${VERSION}. ${ABOUT}

To put it in, type this in WeaverOS's terminal, with the path of the .zip:

  take \"C:\\...\\${NAME}.zip\"

The session asks you before it runs. ${WARNS}
A newer one is put in the same way, and goes on with what this one kept.
`close ${NAME}` closes it, `launch ${NAME}` opens it again, and `drop ${NAME}` takes it out.

It has Zengine and Loom in it, which are under the AGPL-3.0-only: licences\\LICENSE has the text. Its source:
${SOURCE}

What others made is in it too: the folder licences has who, and under what licence.
")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${NAME}.zip" --format=zip "${NAME}" WORKING_DIRECTORY "${TO}" COMMAND_ERROR_IS_FATAL ANY)
message(STATUS "${TO}/${NAME}.zip")
