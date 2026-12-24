# What the checks in this folder load into a session of their own.
living_add_piece(check-piece piece.cpp ABOUT "It counts." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/piece.cpp")
living_add_piece(boxed-piece boxed_piece.cpp ABOUT "It is boxed." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/boxed_piece.cpp")

add_library(check-weave SHARED weave.cpp)
add_library(check-faulty SHARED faulty.cpp)
add_library(check-prober SHARED prober.cpp)
target_include_directories(check-prober PRIVATE "${PROJECT_SOURCE_DIR}/session" "${ZENGINE_DIR}/include")
foreach(weave check-weave check-faulty check-prober)
  target_link_libraries(${weave} PRIVATE loom::core loom::switchboard zengine-warnings)
  set_target_properties(${weave} PROPERTIES PREFIX "")
  loom_weave_build_contract(${weave})
  zen_detail_same_runtime(${weave})
endforeach()
