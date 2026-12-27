# living_add_piece(<name> <sources...> [PARTS <libraries...>] [ASSETS <folder>] [ABOUT <what it is>]
#                  [SOURCE <where its source is>] [VERSION <x.y>] [NATIVE] [FIRM])
#
# A piece for the living session: a zengine game (a GameState and ZEN_GAME) built as a weave
# library, `<name>`, that the session loads and shows in a window of its own. Its assets are
# `assets` beside the CMakeLists.txt unless told otherwise; the session is told where they are when
# the piece is loaded.
#
# PARTS are static and interface libraries it stands on, made before it. The native piece links them, and the boxed
# one takes the sources of them and of what they link. The global property LIVING_PIECE_PARTS says that this is known.
#
# Where `options.json` lies among its assets, what can be set of it stands there, in the form of WeaverOS's own kit/options.json. Then
# `#include <settings.hpp>` has a struct Settings with each of them by its name (piece_settings.cmake). The piece keeps one, called
# `settings`, and its person can change it while it runs. FIRM has them as constants: for one that is settled.
#
# `<name>-zip` is made with it, and built only when it is asked for: the piece as it is handed to
# somebody who builds nothing, `<build>/pieces/<name>.zip`, which `take` in the terminal puts in
# (docs/start.md, "Hand it to somebody"). ABOUT and SOURCE are for the words in it, and
# VERSION is what `apps` calls it by and what an upgrade goes from and to: that of its project unless told otherwise.
#
# `<name>-box` is the same piece as one file for every system, which runs in Loom's box (LivingBox.cmake). It is
# there when -DLIVING_WASI_SDK names a wasi-sdk, and then the .zip has that file, and the library only when NATIVE
# is said: what is handed to somebody else is better boxed.
include("${CMAKE_CURRENT_LIST_DIR}/LivingBox.cmake")
get_filename_component(living_piece_scripts "${CMAKE_CURRENT_LIST_DIR}" ABSOLUTE)
set_property(GLOBAL PROPERTY LIVING_PIECE_SCRIPTS "${living_piece_scripts}")
set_property(GLOBAL PROPERTY LIVING_PIECE_VERSION "${weaveros_VERSION}")
set_property(GLOBAL PROPERTY LIVING_PIECE_PARTS ON)

function(living_add_native name)
  cmake_parse_arguments(PARSE_ARGV 1 piece "" "" "PARTS")
  add_library(${name} SHARED ${piece_UNPARSED_ARGUMENTS})
  set_target_properties(${name} PROPERTIES PREFIX "") # called the same on each system, but for its ending
  target_link_libraries(${name} PRIVATE zengine zengine-warnings ${piece_PARTS})
  target_compile_definitions(${name} PRIVATE ZENGINE_AS_WEAVE)
  loom_weave_build_contract(${name})
  target_precompile_headers(${name} PRIVATE <zengine.hpp>)
  zen_detail_same_runtime(${name})
endfunction()

function(living_add_piece name)
  cmake_parse_arguments(PARSE_ARGV 1 piece "NATIVE;FIRM" "ASSETS;ABOUT;SOURCE;VERSION" "PARTS")
  if(NOT piece_VERSION)
    set(piece_VERSION "${PROJECT_VERSION}") # of the project that makes it
  endif()
  if(NOT piece_ASSETS)
    set(piece_ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/assets")
  endif()
  cmake_path(ABSOLUTE_PATH piece_ASSETS NORMALIZE)
  get_property(scripts GLOBAL PROPERTY LIVING_PIECE_SCRIPTS)
  if(EXISTS "${piece_ASSETS}/options.json")
    set(made "${CMAKE_BINARY_DIR}/pieces/${name}-settings")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${piece_ASSETS}/options.json" "${scripts}/piece_settings.cmake")
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DFROM=${piece_ASSETS}/options.json" "-DTO=${made}/settings.hpp" "-DFIRM=${piece_FIRM}" -P "${scripts}/piece_settings.cmake" COMMAND_ERROR_IS_FATAL ANY)
    add_library(${name}-settings INTERFACE)
    target_include_directories(${name}-settings INTERFACE "${made}")
    list(APPEND piece_PARTS ${name}-settings)
  endif()
  if(LIVING_BOX_ALONE) # box.toolchain.cmake
    add_custom_target(${name}) # the boxed one, which living_box below makes: there is no compiler here for another
  else()
    living_add_native(${name} ${piece_UNPARSED_ARGUMENTS} PARTS ${piece_PARTS})
  endif()
  get_property(version GLOBAL PROPERTY LIVING_PIECE_VERSION)
  set(library "")
  if(NOT LIVING_BOX_ALONE AND (piece_NATIVE OR NOT LIVING_WASI_SDK))
    set(library "$<TARGET_FILE:${name}>")
  endif()
  if(LIVING_WASI_SDK)
    living_box(${name} ${piece_UNPARSED_ARGUMENTS} PARTS ${piece_PARTS})
    set(module "${CMAKE_BINARY_DIR}/pieces/${name}.wasm")
  endif()
  add_custom_target(${name}-zip VERBATIM COMMENT ""
    COMMAND "${CMAKE_COMMAND}" "-DNAME=${name}" "-DLIBRARY=${library}" "-DMODULE=${module}" "-DASSETS=${piece_ASSETS}" "-DABOUT=${piece_ABOUT}" "-DITS_VERSION=${piece_VERSION}"
            "-DSOURCE=${piece_SOURCE}" "-DVERSION=${version}" "-DLICENCES=${ZENGINE_DIR}" "-DTO=${CMAKE_BINARY_DIR}/pieces" -P "${scripts}/piece_zip.cmake")
  add_dependencies(${name}-zip ${name})
  if(TARGET ${name}-box)
    add_dependencies(${name}-zip ${name}-box)
  endif()
  if(LIVING_BOX_ALONE)
    add_dependencies(${name} ${name}-box)
  endif()
  if(NOT TARGET living-pieces)
    add_custom_target(living-pieces) # every piece of a project, each with its .zip: what `weaveros.py make` asks for
  endif()
  add_dependencies(living-pieces ${name}-zip)
endfunction()
