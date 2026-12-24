# A piece as a WebAssembly module, `<name>.wasm`: one file, which every system's session runs in Loom's box.
# living_add_piece makes the target `<name>-box` with this (LivingPiece.cmake) when it knows of a wasi-sdk:
#
#   -DLIVING_WASI_SDK=<folder>        an unpacked wasi-sdk (github.com/WebAssembly/wasi-sdk, 34 is what is tried)
#   -DLIVING_WASI_SDK=wsl:<folder>    on Windows: one that is unpacked in its Linux, which is a third of the size
#
# The engine and Loom's core are compiled once for all the pieces of a build.
set(LIVING_WASI_SDK "" CACHE STRING "An unpacked wasi-sdk, or wsl:<folder> for one in Windows' Linux; empty: pieces are built native alone")

# A path as that compiler knows it.
function(living_box_path out path)
  if(LIVING_WASI_SDK MATCHES "^wsl:" AND path MATCHES "^([A-Za-z]):/(.*)$")
    string(TOLOWER "${CMAKE_MATCH_1}" drive)
    set(path "/mnt/${drive}/${CMAKE_MATCH_2}")
  endif()
  set(${out} "${path}" PARENT_SCOPE)
endfunction()

# <out>: a tool of the sdk's, as a command.
function(living_box_tool out tool)
  if(LIVING_WASI_SDK MATCHES "^wsl:(.*)$")
    set(${out} wsl -e "${CMAKE_MATCH_1}/bin/${tool}" PARENT_SCOPE)
  else()
    set(${out} "${LIVING_WASI_SDK}/bin/${tool}" PARENT_SCOPE)
  endif()
endfunction()

function(living_box_object out source folder)
  get_property(loom GLOBAL PROPERTY LIVING_LOOM_DIR)
  string(REGEX REPLACE "^wsl:" "" sdk "${LIVING_WASI_SDK}")
  get_filename_component(stem "${source}" NAME_WE)
  string(MD5 key "${source}")
  string(SUBSTRING "${key}" 0 6 key)
  set(object "${folder}/${stem}-${key}.o")
  set(where "")
  foreach(each "${loom}/include" "${loom}/src" "${ZENGINE_DIR}/include" "${ZENGINE_DIR}/src" "${ZENGINE_DIR}/third_party")
    cmake_path(NORMAL_PATH each)
    living_box_path(each "${each}")
    list(APPEND where "-I${each}")
  endforeach()
  living_box_path(from "${source}")
  living_box_path(to "${object}")
  living_box_tool(compiler clang++)
  file(MAKE_DIRECTORY "${folder}")
  # The compiler says which headers it read, so that a changed one builds this anew; from Windows' Linux, in its words.
  set(in_our_words "")
  if(LIVING_WASI_SDK MATCHES "^wsl:")
    set(in_our_words COMMAND wsl -e sed -i -E "s,/mnt/([a-z])/,\\1:/,g" "${to}.d")
  endif()
  add_custom_command(OUTPUT "${object}" VERBATIM DEPENDS "${source}" DEPFILE "${object}.d" COMMENT "boxed: ${stem}"
    COMMAND ${compiler} --target=wasm32-wasip1 "--sysroot=${sdk}/share/wasi-sysroot" -std=c++23 -O2 -g0 -fwasm-exceptions -mllvm -wasm-use-legacy-eh=false
            ${where} -DZENGINE_AS_WEAVE -MMD -MF "${to}.d" -MT "${to}" -c "${from}" -o "${to}"
    ${in_our_words})
  set(${out} "${object}" PARENT_SCOPE)
endfunction()

# living_box(<name> <sources...>): the target <name>-box, and its file <build>/pieces/<name>.wasm.
function(living_box name)
  get_property(loom GLOBAL PROPERTY LIVING_LOOM_DIR)
  get_property(engine GLOBAL PROPERTY LIVING_BOX_ENGINE)
  string(REGEX REPLACE "^wsl:" "" sdk "${LIVING_WASI_SDK}")
  if(NOT engine)
    set(folder "${CMAKE_BINARY_DIR}/boxed/engine")
    set(objects "")
    get_target_property(sources zengine SOURCES)
    get_target_property(home zengine SOURCE_DIR)
    foreach(each IN LISTS sources)
      cmake_path(ABSOLUTE_PATH each BASE_DIRECTORY "${home}" NORMALIZE)
      if(each MATCHES "\\.cpp$")
        living_box_object(object "${each}" "${folder}")
        list(APPEND objects "${object}")
      endif()
    endforeach()
    foreach(each IN LISTS _LOOM_WASM_CORE)
      living_box_object(object "${loom}/${each}" "${folder}")
      list(APPEND objects "${object}")
    endforeach()
    set(engine "${folder}/libengine.a")
    set(names "")
    foreach(each IN LISTS objects)
      living_box_path(each "${each}")
      list(APPEND names "${each}")
    endforeach()
    living_box_path(to "${engine}")
    living_box_tool(ar llvm-ar)
    add_custom_command(OUTPUT "${engine}" VERBATIM DEPENDS ${objects} COMMENT "boxed: the engine"
      COMMAND "${CMAKE_COMMAND}" -E rm -f "${engine}" COMMAND ${ar} rcs "${to}" ${names})
    # The parts are made by a target of their own, here and below: MSBuild without its file tracking, as agents' account has it,
    # keeps no order among what one project makes.
    add_custom_target(living-box-engine-parts DEPENDS ${objects})
    add_dependencies(living-box-engine-parts zengine) # which writes the font it carries as a source
    add_custom_target(living-box-engine DEPENDS "${engine}")
    add_dependencies(living-box-engine living-box-engine-parts)
    set_property(GLOBAL PROPERTY LIVING_BOX_ENGINE "${engine}")
  endif()

  set(folder "${CMAKE_BINARY_DIR}/boxed/${name}")
  set(objects "")
  foreach(each IN LISTS ARGN ITEMS "${loom}/cmake/loom-wasm-glue.cpp")
    cmake_path(ABSOLUTE_PATH each BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE)
    if(each MATCHES "\\.cpp$")
      living_box_object(object "${each}" "${folder}")
      list(APPEND objects "${object}")
    endif()
  endforeach()
  set(names "")
  foreach(each IN LISTS objects ITEMS "${engine}")
    living_box_path(each "${each}")
    list(APPEND names "${each}")
  endforeach()
  set(module "${CMAKE_BINARY_DIR}/pieces/${name}.wasm")
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/pieces")
  living_box_path(to "${module}")
  living_box_tool(compiler clang++)
  # A megabyte of stack, as a program has on Windows; and nothing in it that it does not reach.
  add_custom_command(OUTPUT "${module}" VERBATIM DEPENDS ${objects} "${engine}" COMMENT "boxed: ${name}.wasm"
    COMMAND ${compiler} --target=wasm32-wasip1 "--sysroot=${sdk}/share/wasi-sysroot" -O2 -fwasm-exceptions -mexec-model=reactor
            -Wl,-z,stack-size=1048576 -Wl,--gc-sections -Wl,--strip-all ${names} -lunwind -o "${to}")
  add_custom_target(${name}-box-parts DEPENDS ${objects})
  add_custom_target(${name}-box DEPENDS "${module}")
  add_dependencies(${name}-box living-box-engine ${name}-box-parts)
endfunction()
