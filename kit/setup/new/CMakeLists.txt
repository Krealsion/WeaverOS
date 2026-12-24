# @NAME@, an application for WeaverOS.
#
#   cmake -S . -B build
#   cmake --build build --config Release --target @NAME@ --parallel
cmake_minimum_required(VERSION 3.28...4.2)
project(@NAME@ VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The WeaverOS it is built for: the one whose session it is loaded into. `weaveros.py make` says its own, wherever that is by then.
set(WEAVEROS "@WEAVEROS@" CACHE PATH "A clone of WeaverOS")
add_subdirectory("${WEAVEROS}" weaveros EXCLUDE_FROM_ALL)

# For whoever you hand it to, as @NAME@-zip makes it: its version is the project's, above, and ABOUT is what `apps` says of it.
living_add_piece(@NAME@ @NAME@.cpp ABOUT "A list of names, each with a number that counts.")
