// try-fetch: one address asked as the session asks, for a check and by hand. It says how it went, and gives nothing of it away
// but its size and its first line.
//
//     try-fetch <address> [--whether] [--most <bytes>] [--here]
#include "fetch.hpp"

#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
  living::fetch::Question q;
  std::string all;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--whether") q.only_whether = true;
    else if (a == "--here") q.on_this_pc = true;
    else if (a == "--most" && i + 1 < argc) q.most = std::strtoull(argv[++i], nullptr, 10);
    else q.address = a;
  }
  q.take = [&](std::string_view more) { return all += more, true; };
  static constexpr const char* names[] = {"well", "refused", "no network", "not shown", "late", "too much", "half", "let go", "no means"};
  const living::fetch::Answer a = living::fetch::ask(q);
  std::printf("%s, status %d, size %lld, came %zu, again %lld\nelsewhere: %s\nwords: %s\nbegins: %s\n", names[int(a.went)], a.status, (long long)a.size, all.size(), (long long)a.again, a.elsewhere.c_str(), a.words.c_str(),
              all.substr(0, all.find_first_of("\r\n")).substr(0, 200).c_str());
  return a.went == living::fetch::Went::Well ? 0 : 1;
}
