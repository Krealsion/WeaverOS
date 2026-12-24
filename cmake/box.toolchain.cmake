# The box's own compiler, for a project that makes applications for the box alone: with a wasi-sdk, CMake and Ninja, and no
# compiler for this system. `python weaveros.py make` says it to CMake; by hand:
#
#   cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=<WeaverOS>/cmake/box.toolchain.cmake -DLIVING_WASI_SDK=<its folder>
#
# LivingPiece.cmake then makes the boxed one and its .zip, and no native one.
set(LIVING_WASI_SDK "$CACHE{LIVING_WASI_SDK}" CACHE STRING "An unpacked wasi-sdk")
if(LIVING_WASI_SDK STREQUAL "")
  set(LIVING_WASI_SDK "$ENV{LIVING_WASI_SDK}" CACHE STRING "An unpacked wasi-sdk" FORCE)
endif()
cmake_path(SET sdk NORMALIZE "${LIVING_WASI_SDK}")
find_program(living_box_compiler clang++ PATHS "${sdk}/bin" NO_DEFAULT_PATH NO_CACHE)
if(NOT living_box_compiler)
  message(FATAL_ERROR "There is no wasi-sdk at '${sdk}': `needs applications` in WeaverOS's terminal gets it, or say -DLIVING_WASI_SDK=<its folder>")
endif()
set(CMAKE_TRY_COMPILE_PLATFORM_VARIABLES LIVING_WASI_SDK)
set(CMAKE_SYSTEM_NAME WASI)
set(CMAKE_SYSTEM_VERSION 1)
set(CMAKE_SYSTEM_PROCESSOR wasm32)
set(CMAKE_CXX_COMPILER "${living_box_compiler}")
set(CMAKE_CXX_COMPILER_TARGET wasm32-wasip1)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY) # what is tried is no program that could be run
set(LIVING_BOX_ALONE ON)
set(LOOM_CLANG_EMITS_GNU_UNIQUE FALSE) # which Loom asks of a native library, and none is built
