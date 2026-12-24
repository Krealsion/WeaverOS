#include "home.hpp"

#include <small.hpp>
#include <zengine/kept.hpp>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <windows.h>

#include <aclapi.h>
#include <bcrypt.h>
#include <comdef.h>
#include <sddl.h>
#include <wbemidl.h>

#include <algorithm>
#include <chrono>
#include <format>
#include <fstream>
#include <set>
#include <thread>

namespace keeper {

using living::local_time;
using living::path_of;
using living::read_file;
using living::same_name;
using living::utf8;
using living::write_file;
using zen::Kept;

namespace {

/// All that the session's program is. What else is beside it where it is built, such as its tests, stays there.
constexpr const char* session_parts[] = {session_program, "living-core.dll", "SDL3.dll", "wasmtime.dll"};
constexpr const char* python_keeper = "keeper.py"; ///< the one before this: a home may still be kept by it

std::string text_at(const Kept& row, const char* name) {
  const Kept* v = row.find(name);
  return v && v->as_text() ? *v->as_text() : v && v->as_whole() ? std::to_string(*v->as_whole()) : std::string{};
}
Kept read_kept(const fs::path& file) {
  const auto text = read_file(file);
  return text ? Kept::from_text(*text).value_or(Kept{}) : Kept{};
}
unsigned long number(const std::string& s) { return std::strtoul(s.c_str(), nullptr, 10); }

bool good_name(const std::string& s) {
  return !s.empty() && s.size() <= 60 && s != "all" && s != "root" && std::ranges::all_of(s, [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; });
}
constexpr const char* name_rule = "a guest's name is letters, digits, - and _ (and not `all` or `root`)";

std::string random_hex(std::size_t bytes) {
  std::vector<UCHAR> b(bytes);
  if (::BCryptGenRandom(nullptr, b.data(), ULONG(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return {};
  std::string out;
  for (const UCHAR x : b) out += std::format("{:02x}", x);
  return out;
}
std::string sha256(const std::string& s) {
  UCHAR out[32];
  if (::BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(s.data())), ULONG(s.size()), out, sizeof out) != 0) return {};
  std::string hex;
  for (const UCHAR x : out) hex += std::format("{:02x}", x);
  return hex;
}

int free_port(int first = 7766) {
  WSADATA data;
  if (::WSAStartup(MAKEWORD(2, 2), &data) != 0) return first;
  int found = first;
  for (int port = first; port < first + 100; ++port) {
    const SOCKET s = ::socket(AF_INET, SOCK_STREAM, 0);
    const BOOL alone = TRUE;
    ::setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&alone), sizeof alone);
    sockaddr_in at{};
    at.sin_family = AF_INET, at.sin_port = ::htons(u_short(port)), at.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
    const bool ok = ::bind(s, reinterpret_cast<const sockaddr*>(&at), sizeof at) == 0;
    ::closesocket(s);
    if (ok) {
      found = port;
      break;
    }
  }
  ::WSACleanup();
  return found;
}

/// Tried for a while: what has just run may be held a moment longer.
bool moved(const fs::path& from, const fs::path& to, std::string* why) {
  std::error_code bad;
  for (int tries = 0; tries < 20; ++tries) {
    fs::rename(from, to, bad);
    if (!bad) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
  }
  *why = bad.message();
  return false;
}

/// A keeper that is keeping this home now: its number and since when.
struct Keeping {
  unsigned long id = 0;
  std::string since;
};
std::optional<Keeping> keeping(const fs::path& home) {
  const Kept k = read_kept(home / "keeper.json");
  const unsigned long id = number(text_at(k, "pid"));
  if (id == 0) return {};
  const Process p(id);
  const std::string program = p.alive() ? p.program() : "";
  // One that runs while a newer keeper is put into the home has another name since (`install`), and is the keeper still.
  if (!program.starts_with("weaveros-keeper") && !program.starts_with("python")) return {};
  return Keeping{id, text_at(k, "started")};
}

/// A program started by Windows itself, so that it is nobody's child and in no job that ends with whoever
/// asked: its number, or 0 and why.
unsigned long started_apart(const std::wstring& line, const std::wstring& folder, std::string* why) {
  const HRESULT mine = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  unsigned long id = 0;
  HRESULT got = S_OK;
  const char* at = "";
  {
    const auto good = [&](HRESULT h, const char* where) { return got = h, at = where, SUCCEEDED(h); };
    (void)::CoInitializeSecurity(nullptr, -1, nullptr, nullptr, RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE, nullptr);
    IWbemLocator* locator = nullptr;
    IWbemServices* services = nullptr;
    IWbemClassObject *kind = nullptr, *takes = nullptr, *given = nullptr, *answer = nullptr;
    const _bstr_t space(L"ROOT\\CIMV2"), name(L"Win32_Process"), method(L"Create");
    _variant_t command(line.c_str()), from(folder.c_str());
    if (good(::CoCreateInstance(__uuidof(WbemLocator), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&locator)), "finding it") &&
        good(locator->ConnectServer(space, nullptr, nullptr, nullptr, 0, nullptr, nullptr, &services), "reaching it") &&
        good(::CoSetProxyBlanket(services, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE), "speaking as you") &&
        good(services->GetObject(name, 0, nullptr, &kind, nullptr), "its processes") && good(kind->GetMethod(method, 0, &takes, nullptr), "its start") &&
        good(takes->SpawnInstance(0, &given), "its words") && good(given->Put(L"CommandLine", 0, &command, 0), "the line") && good(given->Put(L"CurrentDirectory", 0, &from, 0), "the folder") &&
        good(services->ExecMethod(name, method, 0, nullptr, given, &answer, nullptr), "the start")) {
      _variant_t code, pid;
      answer->Get(L"ReturnValue", 0, &code, nullptr, nullptr), answer->Get(L"ProcessId", 0, &pid, nullptr, nullptr);
      if (code.lVal == 0) id = pid.ulVal;
      else *why = std::format("Windows would not start it: {}", code.lVal);
    } else *why = std::format("Windows' own service for that did not answer ({}: 0x{:08x})", at, std::uint32_t(got));
    for (IUnknown* each : {static_cast<IUnknown*>(answer), static_cast<IUnknown*>(given), static_cast<IUnknown*>(takes), static_cast<IUnknown*>(kind), static_cast<IUnknown*>(services), static_cast<IUnknown*>(locator)})
      if (each) each->Release();
  }
  if (SUCCEEDED(mine)) ::CoUninitialize();
  return id;
}

/// The keeper's program: among the parts of the terminal that asks, or it is itself that.
fs::path keeper_here() {
  wchar_t me[4096] = {};
  ::GetModuleFileNameW(nullptr, me, 4096);
  const fs::path here(me);
  return ::_wcsicmp(here.filename().c_str(), fs::path(own_program).c_str()) == 0 ? here : here.parent_path() / "parts" / own_program;
}

} // namespace

// ---- processes ----

Process::Process(unsigned long id) : _id(id), _h(::OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id)) {}
Process::~Process() {
  if (_h) ::CloseHandle(_h);
}
std::string Process::program() const {
  wchar_t f[2000];
  DWORD n = 2000;
  if (!_h || !::QueryFullProcessImageNameW(_h, 0, f, &n)) return {};
  std::string name = utf8(fs::path(std::wstring(f, n)).filename());
  std::ranges::transform(name, name.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
  return name;
}
bool Process::alive() const { return _h && ::WaitForSingleObject(_h, 0) == WAIT_TIMEOUT; }
unsigned long Process::wait() const {
  DWORD code = 1;
  if (_h) ::WaitForSingleObject(_h, INFINITE), ::GetExitCodeProcess(_h, &code);
  return code;
}

std::optional<Process> running_session(const fs::path& home) {
  const unsigned long id = number(text_at(read_kept(home / "door.json"), "pid"));
  if (id == 0) return {};
  Process p(id);
  if (!p.alive() || p.program() != session_program) return {};
  return p;
}

void say(const fs::path& home, const std::string& words) {
  const std::string line = local_time() + " " + words + "\n";
  std::ofstream(home / "keeper.log", std::ios::binary | std::ios::app) << line;
  std::fputs(line.c_str(), stdout), std::fflush(stdout);
}

// ---- the program ----

bool may_be_home(const fs::path& home) {
  std::error_code bad;
  return !fs::exists(home, bad) || fs::is_empty(home, bad) || fs::exists(home / "guests.json", bad) || fs::exists(home / python_keeper, bad) || fs::exists(home / own_program, bad);
}

Done install(const fs::path& home, const fs::path& from) {
  if (!may_be_home(home)) return {1, "keeper: " + utf8(home) + " holds something, and is no session's home: name another folder"};
  std::error_code bad;
  if (!fs::is_regular_file(from / session_program, bad)) return {2, "keeper: there is no " + std::string(session_program) + " in " + utf8(from)};
  fs::create_directories(home, bad);
  const bool first = !fs::is_regular_file(home / "program" / session_program, bad);
  const fs::path into = home / (first ? "program" : "next");
  fs::remove_all(into, bad);
  fs::create_directories(into, bad);
  for (const char* part : session_parts) {
    if (!fs::is_regular_file(from / part, bad)) continue;
    fs::copy_file(from / part, into / part, fs::copy_options::overwrite_existing, bad);
    if (bad) return {1, "keeper: " + utf8(from / part) + " could not be copied into " + utf8(into) + ": " + bad.message()};
    // What the program that runs never had is put beside it at once: the new core may want it before the next start.
    std::error_code kept;
    if (!first && !fs::exists(home / "program" / part, kept)) fs::copy_file(from / part, home / "program" / part, kept);
  }
  // The keeper as well, so that it runs from the home. One that runs there now may be renamed, and goes on.
  if (const fs::path mine = keeper_here(), its = home / own_program; !fs::equivalent(mine, its, bad)) {
    if (!fs::is_regular_file(mine, bad)) return {1, "keeper: there is no " + utf8(mine)};
    for (const auto& old : fs::directory_iterator(home, bad))
      if (utf8(old.path().filename()).starts_with("weaveros-keeper.before-")) fs::remove(old.path(), bad);
    fs::remove(its, bad);
    if (fs::exists(its, bad)) fs::rename(its, home / std::format("weaveros-keeper.before-{}.exe", ::GetTickCount64()), bad);
    fs::copy_file(mine, its, fs::copy_options::overwrite_existing, bad);
    if (bad) return {1, "keeper: the keeper could not be copied into " + utf8(home) + ": " + bad.message()};
  }
  return {0, "installed into " + utf8(into) + (first ? "" : "; it is put in place the next time the session starts")};
}

Done core(const fs::path& home, const fs::path& from) {
  std::error_code bad;
  const fs::path built = from / "living-core.dll", cores = home / "cores";
  if (!fs::is_regular_file(built, bad)) return {2, "keeper: there is no living-core.dll in " + utf8(from)};
  fs::create_directories(cores, bad);
  std::set<fs::path> old;
  for (const auto& each : fs::directory_iterator(cores, bad))
    if (utf8(each.path().filename()).starts_with("asked-")) old.insert(each.path());
  while (old.size() > 2) fs::remove(*old.begin(), bad), old.erase(old.begin());
  std::string at = local_time();
  std::erase_if(at, [](char c) { return c == '-' || c == ':'; });
  std::ranges::replace(at, ' ', '-');
  const fs::path kept = cores / ("asked-" + at + ".dll");
  fs::copy_file(built, kept, fs::copy_options::overwrite_existing, bad);
  return bad ? Done{1, "keeper: the core could not be kept: " + bad.message()} : Done{0, utf8(kept)};
}

bool put_new_program_in_place(const fs::path& home) {
  const fs::path next = home / "next", program = home / "program", before = home / "program.previous";
  std::error_code bad;
  if (!fs::is_regular_file(next / session_program, bad)) return false;
  std::string why;
  bool ok = true;
  if (fs::is_directory(program, bad)) fs::remove_all(before, bad), ok = moved(program, before, &why);
  if (ok && !(ok = moved(next, program, &why))) {
    std::string ignored;
    (void)moved(before, program, &ignored); // the one before goes on
  }
  if (!ok) {
    say(home, "the new program could not be put in place, so the one before runs on; it is tried again at the next start: " + why + " (is something open in " + utf8(program) + "?)");
    return false;
  }
  say(home, "a new session program is in place; the one before it is in program.previous");
  return true;
}

bool put_previous_back(const fs::path& home) {
  const fs::path program = home / "program", before = home / "program.previous", refused = home / "program.refused";
  std::error_code bad;
  if (!fs::is_regular_file(before / session_program, bad)) return false;
  fs::remove_all(refused, bad);
  std::string why;
  if (!moved(program, refused, &why) || !moved(before, program, &why)) return say(home, "the program before could not be put back: " + why), false;
  say(home, "the new program could not stay up three times running; it is set aside in program.refused, and the one before it is back");
  return true;
}

// ---- the keeper ----

Done start(const fs::path& home) {
  std::error_code bad;
  std::string words;
  if (fs::remove(home / "keeper.stop", bad)) words = "keeper.stop is taken back\n";
  if (const auto k = keeping(home)) return {0, std::format("{}a keeper is already keeping {} (pid {}, since {})", words, utf8(home), k->id, k->since)};
  const fs::path program = home / own_program;
  if (!fs::is_regular_file(program, bad)) return {2, "keeper: install first, so the keeper runs from the home's own copy"};
  std::string why;
  const unsigned long id = started_apart(L"\"" + program.wstring() + L"\" run --home \"" + home.wstring() + L"\"", home.wstring(), &why);
  if (id == 0) return {1, "keeper: it could not be started apart: " + why};
  return {0, std::format("{}the keeper is started apart (pid {}); it writes to {}", words, id, utf8(home / "keeper.log"))};
}

bool is_kept(const fs::path& home) { return keeping(home).has_value(); }

Done status(const fs::path& home) {
  const auto k = keeping(home);
  std::string out = k ? std::format("keeper: pid {}, since {}", k->id, k->since) : "keeper: not running";
  const auto s = running_session(home);
  out += s ? std::format("\nsession: pid {}", s->id()) : "\nsession: not running";
  std::error_code bad;
  if (fs::exists(home / "keeper.stop", bad)) out += "\nkeeper.stop is there: the session is not started again when it ends";
  std::vector<std::string> lines;
  std::ifstream log(home / "keeper.log", std::ios::binary);
  for (std::string line; std::getline(log, line);) {
    lines.push_back(line);
    if (lines.size() > 5) lines.erase(lines.begin());
  }
  for (const std::string& line : lines) out += "\n  " + line;
  return {0, out};
}

Done stop(const fs::path& home) {
  std::error_code bad;
  if (!fs::is_directory(home, bad)) return {0, "there is no session's home at " + utf8(home) + ", so nothing runs there"};
  if (!write_file(home / "keeper.stop", "asked " + local_time() + "\n")) return {1, "keeper: keeper.stop could not be written into " + utf8(home)};
  return {0, "the keeper will not start the session again, and ends when the session ends"};
}

// ---- who may come in ----

namespace {
/// The guests file as it is; false, and why, when it is there and is none.
bool read_guests(const fs::path& file, Kept* guests, std::string* why) {
  const auto text = read_file(file);
  auto all = text ? Kept::from_text(*text) : std::nullopt;
  const Kept* rows = all ? all->find("guests") : nullptr;
  if (!rows || !rows->list() || !std::ranges::all_of(*rows->list(), [](const Kept& g) { return g.map() != nullptr; }))
    return *why = utf8(file) + " could not be read: " + (text ? "it is no guests file" : "it is not there"), false;
  *guests = std::move(*all);
  return true;
}
Kept* guest_called(Kept& guests, const std::string& name) {
  for (Kept& g : *guests.find("guests")->list())
    if (same_name(text_at(g, "name"), name)) return &g;
  return nullptr;
}
void take_out(Kept& row, const char* name) {
  std::erase_if(*row.map(), [&](const auto& each) { return each.first == name; });
}
} // namespace

Done add(const fs::path& home, const Guest& guest) {
  if (!good_name(guest.name)) return {1, std::string("weaveros: ") + name_rule};
  const fs::path file = home / "guests.json";
  std::error_code bad;
  Kept all;
  std::string why, words;
  if (!fs::exists(file, bad)) {
    all["listen"] = std::to_string(guest.listen ? guest.listen : free_port());
    all["guests"] = Kept(Kept::List{});
    fs::create_directories(home, bad);
  } else if (!read_guests(file, &all, &why)) return {1, "weaveros: " + why};
  const auto wrote = [&](std::string said) { return write_file(file, all.to_text() + "\n") ? Done{0, words + said} : Done{1, "weaveros: " + utf8(file) + " could not be written"}; };

  if (!guest.was.empty() && guest.was != guest.name && !guest_called(all, guest.name))
    if (Kept* before = guest_called(all, guest.was); before && text_at(*before, "name") == guest.was) (*before)["name"] = guest.name, words = guest.was + " is called " + guest.name + " from now on\n";

  if (Kept* row = guest_called(all, guest.name)) {
    if (const std::string there = text_at(*row, "name"); there != guest.name) return {1, "weaveros: " + there + " is a guest already, and names that differ in case alone are one"};
    const Kept before = *row;
    if (guest.person) (*row)["person"] = true;
    std::set<std::string> readers(guest.readers.begin(), guest.readers.end());
    if (!guest.readers.empty()) {
      if (const Kept* had = row->find("readers"); had && had->list())
        for (const Kept& r : *had->list())
          if (r.as_text()) readers.insert(*r.as_text());
      Kept list(Kept::List{});
      for (const std::string& r : readers) list.push(r);
      (*row)["readers"] = std::move(list);
    }
    if (*row == before && words.empty()) return {0, guest.name + " is a guest already"};
    std::string by;
    for (const std::string& r : readers) by += (by.empty() ? "" : ", ") + r;
    return wrote(std::format("{} is {}a guest already{}", guest.name, guest.person ? "now a person here, and was " : "", by.empty() ? "" : "; their log is read by " + by + " too"));
  }
  Kept row(Kept::Map{});
  const std::string secret = random_hex(16);
  if (secret.empty()) return {1, "weaveros: Windows gave no random letters for a secret"};
  row["name"] = guest.name, row["credential"] = secret;
  if (guest.person) {
    Kept list(Kept::List{});
    for (const std::string& r : std::set<std::string>(guest.readers.begin(), guest.readers.end())) list.push(r);
    row["person"] = true, row["readers"] = std::move(list);
  }
  all["guests"].push(std::move(row));
  return wrote(guest.name + " may come in, by the credential in " + utf8(file) + ", at once if the session is up");
}

Done pass(const fs::path& home, const std::string& name, std::string account, const std::string& tool) {
  if (!good_name(name)) return {1, std::string("weaveros: ") + name_rule};
  if (account.empty()) account = name;
  const fs::path file = home / "guests.json", to = home / "passes" / (name + ".json");
  Kept all;
  std::string why;
  if (!read_guests(file, &all, &why)) return {1, "weaveros: " + why + "; `add <your name>` makes it"};

  // Whose it is to be, before anything is made.
  BYTE theirs[SECURITY_MAX_SID_SIZE], ours[SECURITY_MAX_SID_SIZE], system[SECURITY_MAX_SID_SIZE];
  const auto look_up = [](const std::wstring& who, BYTE* sid) {
    DWORD n = SECURITY_MAX_SID_SIZE, m = 300;
    wchar_t domain[300];
    SID_NAME_USE use{};
    return ::LookupAccountNameW(nullptr, who.c_str(), sid, &n, domain, &m, &use) && use == SidTypeUser;
  };
  if (!look_up(path_of(account).wstring(), theirs)) return {1, "weaveros: no pass was made: Windows knows no account '" + account + "'"};
  {
    HANDLE token = nullptr;
    BYTE user[300];
    DWORD n = 0, m = SECURITY_MAX_SID_SIZE;
    const bool ok = ::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &token) && ::GetTokenInformation(token, TokenUser, user, sizeof user, &n) &&
                    ::CopySid(SECURITY_MAX_SID_SIZE, ours, reinterpret_cast<TOKEN_USER*>(user)->User.Sid) && ::CreateWellKnownSid(WinLocalSystemSid, nullptr, system, &m);
    if (token) ::CloseHandle(token);
    if (!ok) return {1, "weaveros: no pass was made: Windows would not say who you are"};
  }

  // Closed to everyone else before anything is in it.
  EXPLICIT_ACCESSW may[3] = {};
  DWORD rows = 0;
  const auto let = [&](BYTE* sid, DWORD what) {
    EXPLICIT_ACCESSW& e = may[rows++];
    e.grfAccessPermissions = what, e.grfAccessMode = SET_ACCESS, e.grfInheritance = NO_INHERITANCE;
    e.Trustee.TrusteeForm = TRUSTEE_IS_SID, e.Trustee.ptstrName = reinterpret_cast<LPWSTR>(sid);
  };
  let(system, FILE_ALL_ACCESS), let(ours, FILE_ALL_ACCESS);
  if (!::EqualSid(ours, theirs)) let(theirs, FILE_GENERIC_READ | DELETE);
  PACL list = nullptr;
  std::error_code bad;
  fs::create_directories(to.parent_path(), bad);
  fs::remove(to, bad);
  { std::ofstream(to, std::ios::binary); }
  std::wstring at = to.wstring();
  const DWORD made = ::SetEntriesInAclW(rows, may, nullptr, &list);
  const DWORD closed = made == ERROR_SUCCESS ? ::SetNamedSecurityInfoW(at.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, nullptr, nullptr, list, nullptr) : made;
  if (list) ::LocalFree(list);
  if (closed != ERROR_SUCCESS) return fs::remove(to, bad), Done{1, std::format("weaveros: no pass was made: Windows would not close the file to others (error {})", closed)};

  const std::string secret = random_hex(24), print = sha256(secret);
  if (secret.empty() || print.empty()) return fs::remove(to, bad), Done{1, "weaveros: no pass was made: Windows gave no random letters"};
  Kept* row = guest_called(all, name);
  if (!row) {
    Kept fresh(Kept::Map{});
    fresh["name"] = name;
    all["guests"].push(std::move(fresh));
    row = guest_called(all, name);
  }
  take_out(*row, "credential");
  (*row)["credential_sha256"] = print;
  const std::string called = text_at(*row, "name");
  Kept card(Kept::Map{});
  card["name"] = called, card["listen"] = "127.0.0.1:" + text_at(all, "listen"), card["credential"] = secret;
  {
    std::ofstream out(to, std::ios::binary | std::ios::trunc); // written in place, as a new file would be open to others
    out << card.to_text();
    if (!out.flush()) return {1, "weaveros: the pass could not be written"};
  }
  if (!write_file(file, all.to_text() + "\n")) return fs::remove(to, bad), Done{1, "weaveros: " + utf8(file) + " could not be written"};
  return {0, called + " has a pass, for the Windows account '" + account + "' alone; what let it in before does no more\nIn that account, once:\n  " + tool + " take-pass \"" + utf8(to) + "\""};
}

} // namespace keeper
