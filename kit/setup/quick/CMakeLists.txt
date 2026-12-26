# What every boxed application has in it, made once for each WeaverOS, into its `build/quick`: kit/setup/quick.py says when.
cmake_minimum_required(VERSION 3.28...4.2)
project(quick VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

cmake_path(SET weaveros NORMALIZE "${CMAKE_CURRENT_SOURCE_DIR}/../../..") # the one that this lies in
add_subdirectory("${weaveros}" weaveros EXCLUDE_FROM_ALL)
living_box_common("${CMAKE_CURRENT_SOURCE_DIR}/common.hpp")
