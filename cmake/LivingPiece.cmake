# living_add_piece(<name> <sources...> [ASSETS <folder>])
#
# A piece for the living session: a zengine game (a GameState and ZEN_GAME) built as a weave
# library, `<name>`, that the session loads and shows in a window of its own. Its assets are
# `assets` beside the CMakeLists.txt unless told otherwise; the session is told where they are when
# the piece is loaded.
function(living_add_piece name)
  cmake_parse_arguments(PARSE_ARGV 1 piece "" "ASSETS" "")
  add_library(${name} SHARED ${piece_UNPARSED_ARGUMENTS})
  target_link_libraries(${name} PRIVATE zengine zengine-warnings)
  target_compile_definitions(${name} PRIVATE ZENGINE_AS_WEAVE)
  loom_weave_build_contract(${name})
  target_precompile_headers(${name} PRIVATE <zengine.hpp>)
  zen_detail_same_runtime(${name})
endfunction()
