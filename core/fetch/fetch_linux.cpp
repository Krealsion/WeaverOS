#include "fetch.hpp"

#include <dlfcn.h>

#include <format>
#include <mutex>

namespace living::fetch {

namespace {

// libcurl, opened when it is first asked: WeaverOS runs without it, and says then what does not work. Its numbers are part of what
// it promises not to change (curl/curl.h).
struct Curl {
  void* (*init)() = nullptr;
  int (*set)(void*, int, ...) = nullptr;
  int (*perform)(void*) = nullptr;
  int (*info)(void*, int, ...) = nullptr;
  void (*cleanup)(void*) = nullptr;
  const char* (*words)(int) = nullptr;
};
enum : int {
  WriteData = 10001, Url = 10002, Agent = 10018, ProgressData = 10057, WriteFunction = 20011, ProgressFunction = 20219,
  LowLimit = 19, LowTime = 20, NoProgress = 43, NoBody = 44, Follow = 52, ConnectTimeout = 78, NoSignal = 99, Protocols = 181, TlsVersion = 32,
  Status = 0x200002, ElsewhereUrl = 0x100000 + 31, Size = 0x600000 + 15, Again = 0x600000 + 57
};

const Curl* curl() {
  static Curl c;
  static std::once_flag once;
  std::call_once(once, [] {
    void* lib = nullptr;
    for (const char* name : {"libcurl.so.4", "libcurl-gnutls.so.4", "libcurl-nss.so.4"})
      if (!lib) lib = ::dlopen(name, RTLD_NOW | RTLD_LOCAL);
    if (!lib) return;
    const auto take = [&](auto& to, const char* name) { to = reinterpret_cast<std::remove_reference_t<decltype(to)>>(::dlsym(lib, name)); };
    int (*all)(long) = nullptr;
    take(all, "curl_global_init"), take(c.set, "curl_easy_setopt"), take(c.perform, "curl_easy_perform"), take(c.info, "curl_easy_getinfo"), take(c.cleanup, "curl_easy_cleanup"), take(c.words, "curl_easy_strerror");
    if (all && c.set && c.perform && c.info && c.cleanup && c.words && all(3) == 0) take(c.init, "curl_easy_init");
  });
  return c.init ? &c : nullptr;
}

struct Under {
  const Question& q;
  const Curl& c;
  void* h;
  std::uint64_t got = 0;
  Went why = Went::Well;
};

std::size_t comes(char* part, std::size_t one, std::size_t n, void* to) {
  Under& u = *static_cast<Under*>(to);
  long status = 0;
  u.c.info(u.h, Status, &status);
  if (status != 200) return one * n; // what is said beside a no is not wanted
  if ((u.got += one * n) > u.q.most) return u.why = Went::TooMuch, 0;
  if (u.q.take && !u.q.take({part, one * n})) return u.why = Went::LetGo, 0;
  return one * n;
}
int goes_on(void* to, std::int64_t of, std::int64_t, std::int64_t, std::int64_t) {
  Under& u = *static_cast<Under*>(to);
  if (u.q.stop.stop_requested()) return u.why = Went::LetGo, 1;
  if (of > 0 && std::uint64_t(of) > u.q.most) {
    long status = 0;
    u.c.info(u.h, Status, &status);
    if (status == 200) return u.why = Went::TooMuch, 1;
  }
  return 0;
}

} // namespace

Answer ask(const Question& q) {
  const Address to = parts_of(q.address);
  const bool here = q.on_this_pc && to.kind == "http" && to.host == "127.0.0.1";
  if (to.host.empty() || (to.kind != "https" && !here)) return {Went::Refused, "that is no https address"};
  const Curl* c = curl();
  void* h = c ? c->init() : nullptr;
  if (!h) return {Went::NoMeans, "there is no libcurl"};
  Under u{q, *c, h};
  bool ok = c->set(h, Url, q.address.c_str()) == 0 && c->set(h, Agent, "WeaverOS") == 0 && c->set(h, Protocols, long(here ? 1 : 2)) == 0 && c->set(h, TlsVersion, 6L) == 0 && c->set(h, Follow, 0L) == 0;
  ok = ok && c->set(h, NoBody, q.only_whether ? 1L : 0L) == 0 && c->set(h, NoSignal, 1L) == 0 && c->set(h, ConnectTimeout, 15L) == 0 && c->set(h, LowLimit, 1L) == 0 && c->set(h, LowTime, 30L) == 0;
  ok = ok && c->set(h, WriteFunction, &comes) == 0 && c->set(h, WriteData, &u) == 0 && c->set(h, NoProgress, 0L) == 0 && c->set(h, ProgressFunction, &goes_on) == 0 && c->set(h, ProgressData, &u) == 0;
  const int went = ok ? c->perform(h) : -1;
  Answer a{Went::Well};
  long status = 0;
  const char* elsewhere = nullptr;
  std::int64_t size = -1, again = 0;
  c->info(h, Status, &status), c->info(h, ElsewhereUrl, &elsewhere), c->info(h, Size, &size), c->info(h, Again, &again);
  a.status = int(status), a.elsewhere = elsewhere ? elsewhere : "", a.size = size, a.again = again > 0 ? again : -1;
  if (went != 0) {
    a.words = went < 0 ? "libcurl would not be told how" : std::format("libcurl's error {}: {}", went, c->words(went));
    switch (went) {
    case -1: a.went = Went::NoMeans; break;
    case 5: case 6: case 7: a.went = Went::NoNetwork; break;
    case 28: a.went = u.got ? Went::Half : Went::Late; break;
    case 35: case 51: case 58: case 60: case 77: case 80: case 83: a.went = Went::NotShown; break;
    default: a.went = Went::Half;
    }
    if (u.why != Went::Well) a.went = u.why;
  }
  c->cleanup(h);
  return a;
}

} // namespace living::fetch
