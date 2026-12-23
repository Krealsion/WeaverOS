// The pipe into root by itself: whom Windows lets near it, and what is no way in. What the session asks of
// whoever comes is tried in kit/checks/root.py.
#include "root_pipe.hpp"

#include <zengine/rehearsal.hpp>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <aclapi.h>
#include <sddl.h>

#include <string>

using living::RootPipe;

namespace {
HANDLE knock(const std::string& name, DWORD want) {
  return ::CreateFileA(name.c_str(), want, 0, nullptr, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
}
} // namespace

ZEN_TEST("a pipe of its name that was made before is an error, and no trap") {
  const char* name = "\\\\.\\pipe\\weaveros-root-test-first";
  const HANDLE trap = ::CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE, PIPE_UNLIMITED_INSTANCES, 100, 100, 0, nullptr);
  ZEN_CHECK(trap != INVALID_HANDLE_VALUE);
  RootPipe late(RootPipe::high, {}, "test-first");
  ZEN_CHECK(late.name().empty() && late.trouble().find("could not be made") != std::string::npos);
  ::CloseHandle(trap);
}

ZEN_TEST("this user and administrators may open it, and nobody else") {
  RootPipe pipe(RootPipe::high, {}, "test-list");
  ZEN_CHECK(!pipe.name().empty());
  const HANDLE h = knock(pipe.name(), READ_CONTROL | GENERIC_READ | GENERIC_WRITE);
  ZEN_CHECK(h != INVALID_HANDLE_VALUE);
  PSECURITY_DESCRIPTOR sd = nullptr;
  ZEN_CHECK_SAME(::GetSecurityInfo(h, SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, nullptr, nullptr, &sd), DWORD(ERROR_SUCCESS));
  char* said = nullptr;
  ::ConvertSecurityDescriptorToStringSecurityDescriptorA(sd, SDDL_REVISION_1, DACL_SECURITY_INFORMATION, &said, nullptr);
  const std::string list = said ? said : "";
  std::size_t rows = 0;
  for (std::size_t at = 0; (at = list.find("(A;", at)) != std::string::npos; ++at) ++rows;
  ZEN_CHECK_SAME(rows, std::size_t(2));
  ZEN_CHECK(list.starts_with("D:P") && list.find(";;;BA)") != std::string::npos && list.find(";;;S-1-5-21-") != std::string::npos);
  ::LocalFree(said), ::LocalFree(sd), ::CloseHandle(h);
}

ZEN_TEST("one is there at a time, and the pipe goes with its object") {
  std::string name;
  {
    RootPipe pipe(RootPipe::high, {});
    name = pipe.name();
    const HANDLE one = knock(name, GENERIC_READ | GENERIC_WRITE);
    ZEN_CHECK(one != INVALID_HANDLE_VALUE);
    ZEN_CHECK(knock(name, GENERIC_READ | GENERIC_WRITE) == INVALID_HANDLE_VALUE);
    ::CloseHandle(one);
  }
  ZEN_CHECK(knock(name, GENERIC_READ | GENERIC_WRITE) == INVALID_HANDLE_VALUE);
}

ZEN_TEST("letters are drawn from those that are given, and are not the same twice") {
  const std::string a = living::unguessed(40, "ABC"), b = living::unguessed(40, "ABC");
  ZEN_CHECK(a.size() == 40 && a.find_first_not_of("ABC") == std::string::npos && a != b);
}
