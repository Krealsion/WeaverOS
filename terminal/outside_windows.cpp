#include "outside.hpp"
#include "line_words.hpp"

#include <zengine/words.hpp>
#include <zengine/assets.hpp>

#include <algorithm>
#include <set>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <aclapi.h>
#include <sddl.h>
#undef small // Windows has a word of its own there

namespace terminal {

std::string of_another_pc(const std::string& line) {
  const auto slash = [](char c) { return c == '\\' || c == '/'; };
  const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
  for (const Word& w : words_of(line))
    for (std::size_t at = 0; at + 1 < w.text.size(); ++at) {
      const std::string& s = w.text;
      if (at > 0 && !std::string_view("=:,;(['{").contains(s[at - 1])) continue; // where a path can begin: `path=\\there\x`
      const bool on = at > 0 && s[at - 1] == ':' && !small(s.substr(0, at)).ends_with("file:"); // https://, and C:\\x is C:\x
      if (slash(s[at]) && slash(s[at + 1]) && !on && std::any_of(s.begin() + std::ptrdiff_t(at) + 2, s.end(), [&](char c) { return !slash(c); })) return s;
      const wchar_t drive[] = {wchar_t(s[at]), L':', L'\\', 0};
      if (letter(s[at]) && s[at + 1] == ':' && ::GetDriveTypeW(drive) == DRIVE_REMOTE) return s;
    }
  return {};
}

namespace {
struct Local {
  void* it = nullptr;
  ~Local() { ::LocalFree(it); }
};
std::vector<BYTE> me() {
  HANDLE token = nullptr;
  std::vector<BYTE> out;
  if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &token)) return out;
  DWORD n = 0;
  ::GetTokenInformation(token, TokenUser, nullptr, 0, &n);
  out.resize(n);
  if (!::GetTokenInformation(token, TokenUser, out.data(), n, &n)) out.clear();
  ::CloseHandle(token);
  return out;
}
bool somebody_else(PSID who, const std::vector<BYTE>& mine) {
  if (!mine.empty() && ::EqualSid(who, reinterpret_cast<const TOKEN_USER*>(mine.data())->User.Sid)) return false;
  for (const WELL_KNOWN_SID_TYPE each : {WinLocalSystemSid, WinBuiltinAdministratorsSid, WinCreatorOwnerSid, WinCreatorOwnerRightsSid})
    if (::IsWellKnownSid(who, each)) return false;
  Local words; // Windows' own installer has no number in that list
  wchar_t* said = nullptr;
  if (!::ConvertSidToStringSidW(who, &said)) return true;
  words.it = said;
  return std::wstring_view(said) != L"S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464";
}
std::string name_of(PSID who) {
  wchar_t name[256] = {}, domain[256] = {};
  DWORD n = 256, d = 256;
  SID_NAME_USE use{};
  if (::LookupAccountSidW(nullptr, who, name, &n, domain, &d, &use)) return zen::detail::utf8(std::filesystem::path(name));
  wchar_t* said = nullptr;
  if (!::ConvertSidToStringSidW(who, &said)) return "somebody";
  const Local words{said};
  return zen::detail::utf8(std::filesystem::path(said));
}
void look(const std::filesystem::path& at, const std::vector<BYTE>& mine, std::set<std::string>& out) {
  PSID owner = nullptr;
  PACL list = nullptr;
  PSECURITY_DESCRIPTOR all = nullptr;
  if (::GetNamedSecurityInfoW(at.c_str(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &owner, nullptr, &list, nullptr, &all) != ERROR_SUCCESS)
    return void(out.insert("whoever: Windows does not say who"));
  const Local kept{all};
  if (!list) return void(out.insert("everybody"));
  if (owner && somebody_else(owner, mine)) out.insert(name_of(owner));
  constexpr DWORD writes = FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_DELETE_CHILD | DELETE | WRITE_DAC | WRITE_OWNER | GENERIC_WRITE | GENERIC_ALL;
  for (DWORD i = 0; i < list->AceCount; ++i) {
    void* row = nullptr;
    if (!::GetAce(list, i, &row)) continue;
    const auto& head = *static_cast<const ACE_HEADER*>(row);
    if (head.AceType != ACCESS_ALLOWED_ACE_TYPE || (head.AceFlags & INHERIT_ONLY_ACE)) continue;
    auto& one = *static_cast<ACCESS_ALLOWED_ACE*>(row);
    if (PSID who = &one.SidStart; (one.Mask & writes) && somebody_else(who, mine)) out.insert(name_of(who));
  }
}
} // namespace

std::string rights_around(const std::filesystem::path& file) {
  PSECURITY_DESCRIPTOR all = nullptr;
  constexpr SECURITY_INFORMATION what = OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION;
  if (::GetNamedSecurityInfoW(file.parent_path().c_str(), SE_FILE_OBJECT, what, nullptr, nullptr, nullptr, nullptr, &all) != ERROR_SUCCESS) return {};
  const Local kept{all};
  wchar_t* said = nullptr;
  if (!::ConvertSecurityDescriptorToStringSecurityDescriptorW(all, SDDL_REVISION_1, what, &said, nullptr)) return {};
  const Local words{said};
  return zen::detail::utf8(std::filesystem::path(said));
}

std::string who_else_writes(const std::filesystem::path& file) {
  std::set<std::string> all;
  const std::vector<BYTE> mine = me();
  look(file, mine, all), look(file.parent_path(), mine, all);
  std::string out;
  for (const std::string& each : all) out += (out.empty() ? "" : ", ") + each;
  return out;
}

} // namespace terminal
