# The garden of the practice rooms, in two builds that one can tell apart at a glance. make.py builds them and lays them here.
cmake_minimum_required(VERSION 3.28...4.2)
project(garden VERSION 1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(WEAVEROS "${CMAKE_CURRENT_SOURCE_DIR}/../../.." CACHE PATH "A clone of WeaverOS")
add_subdirectory("${WEAVEROS}" weaveros EXCLUDE_FROM_ALL)

foreach(build 1 2)
  living_add_piece(garden-${build} garden-${build}.cpp VERSION ${build} ABOUT "A bed with five plants, to water." SOURCE "https://github.com/Krealsion/WeaverOS, help/rooms/garden")
endforeach()
