# weaveros_often(<target> [<another of ours, whose it takes>]): what nearly every file of a large target reads first is read once for
# all of them, and kept beside the build: the headers of the C++ library, and Zengine's. Only what stays as it is from day to day is
# here, since a change in it makes the whole target anew. A file names what it uses all the same, and is built without this too:
# -DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON.
function(weaveros_often target)
  if(CMAKE_DISABLE_PRECOMPILE_HEADERS)
    return()
  endif()
  get_target_property(type ${target} TYPE)
  if(ARGN AND (MSVC OR NOT type STREQUAL "EXECUTABLE")) # GCC compiles a program with other words than a library, and takes nothing from one
    target_precompile_headers(${target} REUSE_FROM ${ARGN})
  else()
    target_precompile_headers(${target} PRIVATE
      <algorithm> <array> <atomic> <charconv> <chrono> <cmath> <condition_variable> <cstdint> <cstdio> <cstdlib> <cstring> <ctime> <deque>
      <exception> <filesystem> <format> <fstream> <functional> <iterator> <map> <memory> <mutex> <optional> <ranges> <set> <span> <sstream>
      <stdexcept> <string> <string_view> <system_error> <thread> <tuple> <unordered_map> <unordered_set> <utility> <variant> <vector>
      <zengine.hpp>)
  endif()
endfunction()
