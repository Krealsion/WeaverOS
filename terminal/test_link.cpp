// The terminal's way in says nothing to a program that is not the session whose door it is (core/door), and what it says to
// one that is, is its secret: so what listens here hears it only where the door's file names this very process.
#include "link.hpp"

#include <door.hpp>

#include <zengine/rehearsal.hpp>

#include <winsock2.h>
#include <windows.h>

#include <chrono>
#include <format>
#include <fstream>
#include <random>
#include <string>
#include <thread>

namespace fs = std::filesystem;

namespace {
/// What a program hears that sits where a session's door is said to be, and what the terminal says of it.
std::pair<std::string, std::string> heard(const std::string& pid, const std::string& began) {
  WSADATA data;
  (void)::WSAStartup(MAKEWORD(2, 2), &data);
  const SOCKET s = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in at{};
  at.sin_family = AF_INET, at.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
  int n = sizeof at;
  ZEN_CHECK(::bind(s, reinterpret_cast<const sockaddr*>(&at), n) == 0 && ::listen(s, 5) == 0 && ::getsockname(s, reinterpret_cast<sockaddr*>(&at), &n) == 0);
  const fs::path home = fs::temp_directory_path() / std::format("test-terminal-link-{:08x}", std::random_device{}());
  fs::create_directories(home);
  std::ofstream(home / "door.json") << std::format(R"({{"listen": "127.0.0.1:{}", "pid": "{}", "began": "{}"}})", ::ntohs(at.sin_port), pid, began);
  std::ofstream(home / "guests.json") << R"({"guests": [{"name": "ada", "credential": "the-secret"}]})";
  std::string all, words;
  {
    terminal::Link link({home, "ada", 100, {}});
    fd_set one;
    timeval wait{1, 0};
    FD_ZERO(&one);
    FD_SET(s, &one);
    if (::select(0, &one, nullptr, nullptr, &wait) > 0) {
      const SOCKET c = ::accept(s, nullptr, nullptr);
      const DWORD most = 500;
      (void)::setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&most), sizeof most);
      char some[512];
      for (int got; (got = ::recv(c, some, sizeof some, 0)) > 0;) all.append(some, std::size_t(got));
      ::closesocket(c);
    }
    for (int i = 0; i < 40 && (words = link.standing().words) == "not connected yet"; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
  ::closesocket(s);
  std::error_code ignored;
  fs::remove_all(home, ignored);
  return {all, words};
}
} // namespace

ZEN_TEST("a secret is said to the session whose door it is, and to no other program that listens there") {
  const std::string pid = std::to_string(::GetCurrentProcessId()), began = living::began(::GetCurrentProcessId());
  ZEN_CHECK(heard(pid, began).first.find("the-secret") != std::string::npos);
  const auto [another, why] = heard(std::to_string(::GetCurrentProcessId() + 4), began);
  ZEN_CHECK_SAME(another, std::string());
  ZEN_CHECK(why.find("is not the session") != std::string::npos && why.find("nothing was said") != std::string::npos);
  const auto [again, later] = heard(pid, std::to_string(std::stoll(began) - 10'000'000));
  ZEN_CHECK_SAME(again, std::string());
  ZEN_CHECK(later.find("began at another time") != std::string::npos);
}
