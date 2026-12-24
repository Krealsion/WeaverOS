# weaveros-ask: the session's dialog on Linux, a program of its own that the session starts for each question (main.cpp).
# Windows has a dialog of its own (session/dialog_windows.cpp).
add_library(ask-sheet STATIC sheet.cpp sheet.hpp)
target_include_directories(ask-sheet PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(ask-sheet PUBLIC zengine PRIVATE zengine-warnings)

add_executable(weaveros-ask main.cpp hands.cpp hands.hpp)
target_link_libraries(weaveros-ask PRIVATE ask-sheet zengine-player zengine-warnings ${CMAKE_DL_LIBS})
target_link_options(weaveros-ask PRIVATE "LINKER:-rpath,$ORIGIN" "LINKER:--as-needed" "LINKER:--gc-sections")
set_target_properties(weaveros-ask PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:living-session>")
add_dependencies(living-session weaveros-ask)

zen_add_test(test-sheet test_sheet.cpp)
target_link_libraries(test-sheet PRIVATE ask-sheet)
