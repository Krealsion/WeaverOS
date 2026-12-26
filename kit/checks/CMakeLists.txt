# What the checks in this folder load into a session of their own.
living_add_piece(check-piece piece.cpp ABOUT "It counts." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/piece.cpp")
living_add_piece(boxed-piece boxed_piece.cpp ABOUT "It is boxed." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/boxed_piece.cpp")
living_add_piece(check-wants wants_more.cpp ABOUT "It wants more." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/wants_more.cpp")
living_add_piece(check-ticks ticks.cpp ABOUT "It shows its seconds." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/ticks.cpp")
living_add_piece(check-text text.cpp ABOUT "It plays a text." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/text.cpp")
living_add_piece(check-sized sized.cpp ABOUT "It shows its size." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/sized.cpp")
living_add_piece(check-lively lively.cpp ABOUT "It goes on by itself." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/lively.cpp")
living_add_piece(check-full full/full.cpp ABOUT "It keeps more and more." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/full")
living_add_piece(check-jar jar/jar.cpp ABOUT "A jar." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/jar")
foreach(other names carried more order poems) # the same as somebody changed it
  living_add_piece(check-jar-${other} jar/${other}.cpp ABOUT "A jar, changed." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/jar")
endforeach()
living_add_piece(check-settled settled/settled.cpp ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/settled/assets" ABOUT "It can be set." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/settled")
living_add_piece(check-settled-firm settled/settled.cpp FIRM ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/settled/assets" ABOUT "It was settled." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/settled")
living_add_piece(check-settled-second settled/second.cpp ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/settled/second" ABOUT "It can be set otherwise." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/settled")

add_executable(check-table a_table.cpp)
target_link_libraries(check-table PRIVATE zengine-warnings)
zen_detail_same_runtime(check-table)
if(MSVC) # getenv is asked at its start
  target_compile_definitions(check-table PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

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

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_library(check-falls-late SHARED falls_late.cpp)
  set_target_properties(check-falls-late PROPERTIES PREFIX "")
  target_link_libraries(check-falls-late PRIVATE ${CMAKE_DL_LIBS})
endif()

if(WIN32) # what holds another's window as a person does
  living_add_piece(check-hand hand.cpp ABOUT "It holds a window." SOURCE "https://github.com/Krealsion/WeaverOS, kit/checks/hand.cpp")
endif()

if(WIN32) # what tries to get out of a practice room
  add_library(check-escape SHARED escape.cpp)
  target_include_directories(check-escape PRIVATE "${ZENGINE_DIR}/include")
  target_link_libraries(check-escape PRIVATE loom::core loom::switchboard zengine-warnings ws2_32 advapi32)
  target_compile_definitions(check-escape PRIVATE _WINSOCK_DEPRECATED_NO_WARNINGS WIN32_LEAN_AND_MEAN NOMINMAX)
  set_target_properties(check-escape PROPERTIES PREFIX "")
  loom_weave_build_contract(check-escape)
  zen_detail_same_runtime(check-escape)
endif()
