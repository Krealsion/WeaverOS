# What keeps the session up and looks after its home (docs/keeper.md): a program with no window, which needs
# nothing beside it. It is copied into the home it keeps.
add_library(weaveros-home STATIC home.cpp home.hpp keep.cpp keep.hpp system.hpp)
target_include_directories(weaveros-home PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/session")
target_link_libraries(weaveros-home PUBLIC zengine living-home living-secret living-door PRIVATE zengine-warnings)
if(WIN32)
  target_sources(weaveros-home PRIVATE system_windows.cpp)
  target_link_libraries(weaveros-home PRIVATE ws2_32 advapi32 userenv)
else()
  target_sources(weaveros-home PRIVATE system_linux.cpp)
endif()
zen_detail_same_runtime(weaveros-home)

add_executable(weaveros-keeper main.cpp)
target_link_libraries(weaveros-keeper PRIVATE weaveros-home zengine-warnings)
zen_detail_same_runtime(weaveros-keeper)
zen_detail_utf8_names(weaveros-keeper)
weaveros_described(weaveros-keeper "WeaverOS keeper: starts your session again when it ends")
set_target_properties(weaveros-keeper PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/weaveros/parts/$<0:>" PDB_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

zen_add_test(test-keep test_keep.cpp)
target_link_libraries(test-keep PRIVATE weaveros-home)
