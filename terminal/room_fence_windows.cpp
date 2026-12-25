#include "room_fence.hpp"
#include "program.hpp"

#include <door.hpp>
#include <small.hpp>

#include <format>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <aclapi.h>
#include <sddl.h>
#include <userenv.h>

namespace terminal {

namespace {
using living::path_of;

constexpr DWORD most_programs = 12;
constexpr SIZE_T most_memory = SIZE_T(2) << 30;

std::string windows_says(const char* what, DWORD error) { return std::format("{} (Windows' error {})", what, error); }
std::wstring wide(const std::string& s) { return path_of(s).wstring(); }

std::wstring of_user() {
  HANDLE token = nullptr;
  std::vector<std::uint64_t> room(64);
  DWORD n = 0;
  std::wstring out;
  if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &token)) return out;
  if (LPWSTR text = nullptr; ::GetTokenInformation(token, TokenUser, room.data(), DWORD(room.size() * sizeof(std::uint64_t)), &n) &&
                             ::ConvertSidToStringSidW(reinterpret_cast<const TOKEN_USER*>(room.data())->User.Sid, &text))
    out = text, ::LocalFree(text);
  ::CloseHandle(token);
  return out;
}

/// What is made in this folder from now on may be used by the room too.
bool open_to(PSID who, const std::filesystem::path& folder, DWORD rights) {
  PACL old = nullptr, all = nullptr;
  PSECURITY_DESCRIPTOR has = nullptr;
  std::wstring name = folder.wstring();
  if (::GetNamedSecurityInfoW(name.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &old, nullptr, &has) != ERROR_SUCCESS) return false;
  EXPLICIT_ACCESSW one{};
  one.grfAccessPermissions = rights, one.grfAccessMode = GRANT_ACCESS, one.grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
  one.Trustee.TrusteeForm = TRUSTEE_IS_SID, one.Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP, one.Trustee.ptstrName = static_cast<LPWSTR>(who);
  const bool ok = ::SetEntriesInAclW(1, &one, old, &all) == ERROR_SUCCESS &&
                  ::SetNamedSecurityInfoW(name.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, all, nullptr) == ERROR_SUCCESS;
  if (all) ::LocalFree(all);
  ::LocalFree(has);
  return ok;
}

bool in_container(HANDLE process) {
  HANDLE token = nullptr;
  DWORD is = 0, n = 0;
  if (!::OpenProcessToken(process, TOKEN_QUERY, &token)) return false;
  const bool ok = ::GetTokenInformation(token, TokenIsAppContainer, &is, sizeof is, &n) && is != 0;
  ::CloseHandle(token);
  return ok;
}
} // namespace

struct Fence::Impl {
  std::wstring name, desktop_name;
  std::string trouble, rest;
  PSID sid = nullptr;
  HANDLE job = nullptr, to = nullptr, from = nullptr;
  HDESK desktop = nullptr;

  /// What went wrong, or nothing.
  std::string make(const std::filesystem::path& own, const std::filesystem::path& programs);
};

std::string Fence::missing() { return {}; }
std::string Fence::system_folder() {
  wchar_t at[MAX_PATH] = {};
  return ::GetSystemWindowsDirectoryW(at, MAX_PATH) ? living::utf8(std::filesystem::path(at)) : std::string();
}
bool Fence::around_us() { return in_container(::GetCurrentProcess()); }
void Fence::forget(const std::string& name) { (void)::DeleteAppContainerProfile(wide(name).c_str()); }
const std::string& Fence::trouble() const { return _->trouble; }

Fence::Fence(const std::string& name, const std::filesystem::path& own, const std::filesystem::path& programs) : _(std::make_unique<Impl>()) {
  _->name = wide(name), _->desktop_name = _->name;
  _->trouble = _->make(own, programs);
}

std::string Fence::Impl::make(const std::filesystem::path& own, const std::filesystem::path& programs) {
  Impl& i = *this;
  if (const HRESULT got = ::CreateAppContainerProfile(i.name.c_str(), L"WeaverOS practice room", L"Holds a practice room of WeaverOS's help in, and goes with it", nullptr, 0, &i.sid); FAILED(got))
    return std::format("Windows made no fence for a practice room (its error {:08x})", std::uint32_t(got));
  if (!open_to(i.sid, own, FILE_GENERIC_READ | FILE_GENERIC_WRITE | FILE_GENERIC_EXECUTE | DELETE) || !open_to(i.sid, programs, FILE_GENERIC_READ | FILE_GENERIC_EXECUTE))
    return windows_says("the room could not be given its own folder", ::GetLastError());

  // Its windows, if there are any, are on a desktop that nobody sees.
  LPWSTR its = nullptr;
  (void)::ConvertSidToStringSidW(i.sid, &its);
  const std::wstring who = L"D:(A;;GA;;;" + of_user() + L")(A;;GA;;;" + (its ? its : L"") + L")S:(ML;;NW;;;LW)";
  if (its) ::LocalFree(its);
  SECURITY_ATTRIBUTES rights{sizeof rights, nullptr, FALSE};
  if (!::ConvertStringSecurityDescriptorToSecurityDescriptorW(who.c_str(), SDDL_REVISION_1, &rights.lpSecurityDescriptor, nullptr))
    return windows_says("the room got no desktop of its own", ::GetLastError());
  i.desktop = ::CreateDesktopW(i.desktop_name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, &rights);
  ::LocalFree(rights.lpSecurityDescriptor);
  if (!i.desktop) return windows_says("the room got no desktop of its own", ::GetLastError());

  i.job = ::CreateJobObjectW(nullptr, nullptr);
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION most{};
  most.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS | JOB_OBJECT_LIMIT_JOB_MEMORY;
  most.BasicLimitInformation.ActiveProcessLimit = most_programs, most.JobMemoryLimit = most_memory;
  // No clipboard, neither to read nor to write, none of the windows outside, no change to how Windows is set, and no signing out.
  JOBOBJECT_BASIC_UI_RESTRICTIONS none{JOB_OBJECT_UILIMIT_HANDLES | JOB_OBJECT_UILIMIT_READCLIPBOARD | JOB_OBJECT_UILIMIT_WRITECLIPBOARD | JOB_OBJECT_UILIMIT_SYSTEMPARAMETERS |
                                       JOB_OBJECT_UILIMIT_DISPLAYSETTINGS | JOB_OBJECT_UILIMIT_GLOBALATOMS | JOB_OBJECT_UILIMIT_DESKTOP | JOB_OBJECT_UILIMIT_EXITWINDOWS};
  if (!i.job || !::SetInformationJobObject(i.job, JobObjectExtendedLimitInformation, &most, sizeof most) || !::SetInformationJobObject(i.job, JobObjectBasicUIRestrictions, &none, sizeof none))
    return windows_says("the room's programs could not be held together", ::GetLastError());
  return {};
}

void Fence::end() {
  if (!_->job) return;
  ::TerminateJobObject(_->job, 1);
  JOBOBJECT_BASIC_ACCOUNTING_INFORMATION now{};
  for (int k = 0; k < 500 && ::QueryInformationJobObject(_->job, JobObjectBasicAccountingInformation, &now, sizeof now, nullptr) && now.ActiveProcesses > 0; ++k) ::Sleep(10);
}

Fence::~Fence() {
  Impl& i = *_;
  end();
  if (i.job) ::CloseHandle(i.job);
  if (i.to) ::CloseHandle(i.to);
  if (i.from) ::CloseHandle(i.from);
  if (i.desktop) ::CloseDesktop(i.desktop);
  if (i.sid) ::FreeSid(i.sid), (void)::DeleteAppContainerProfile(i.name.c_str());
}

std::string Fence::start(const Start& what) {
  Impl& i = *_;
  if (!i.trouble.empty()) return i.trouble;
  SECURITY_ATTRIBUTES handed{sizeof handed, nullptr, TRUE};
  HANDLE in = nullptr, out = nullptr;
  const bool spoken_with = what.says.empty();
  if (spoken_with) {
    ::CreatePipe(&in, &i.to, &handed, 0), ::CreatePipe(&i.from, &out, &handed, 0);
    ::SetHandleInformation(i.to, HANDLE_FLAG_INHERIT, 0), ::SetHandleInformation(i.from, HANDLE_FLAG_INHERIT, 0);
  } else {
    in = ::CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &handed, OPEN_EXISTING, 0, nullptr);
    out = ::CreateFileW(what.says.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &handed, CREATE_ALWAYS, 0, nullptr);
  }
  std::wstring all; // its surroundings: a program that is given none gets ours, and in those a person may have secrets
  for (const auto& [name, value] : what.surroundings) all += wide(name) + L"=" + wide(value) + L'\0';
  all += L'\0';

  SECURITY_CAPABILITIES fence{i.sid, nullptr, 0, 0};
  HANDLE those[] = {in, out}; // and nothing else that is open in this program
  SIZE_T room = 0;
  ::InitializeProcThreadAttributeList(nullptr, 3, 0, &room);
  std::vector<char> list(room);
  STARTUPINFOEXW how{};
  how.StartupInfo.cb = sizeof how, how.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  how.StartupInfo.hStdInput = in, how.StartupInfo.hStdOutput = how.StartupInfo.hStdError = out;
  how.StartupInfo.lpDesktop = i.desktop_name.data();
  how.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(list.data());
  PROCESS_INFORMATION made{};
  std::wstring line = start_of(what.program, what.words);
  BOOL ok = ::InitializeProcThreadAttributeList(how.lpAttributeList, 3, 0, &room) &&
            ::UpdateProcThreadAttribute(how.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_SECURITY_CAPABILITIES, &fence, sizeof fence, nullptr, nullptr) &&
            ::UpdateProcThreadAttribute(how.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, those, sizeof those, nullptr, nullptr) &&
            ::UpdateProcThreadAttribute(how.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, &i.job, sizeof i.job, nullptr, nullptr); // from its birth, so that none is left if we end now
  ok = ok && ::CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT, all.data(),
                              what.folder.c_str(), &how.StartupInfo, &made);
  DWORD error = ::GetLastError();
  ::DeleteProcThreadAttributeList(how.lpAttributeList);
  ::CloseHandle(in), ::CloseHandle(out);
  if (!ok) return windows_says("a program of the room's could not be started", error);
  // It has not done anything yet. It does so only when it is held: in the fence by Windows' own word, and in the job.
  BOOL together = FALSE;
  const bool held = in_container(made.hProcess) && ::IsProcessInJob(made.hProcess, i.job, &together) && together;
  error = ::GetLastError();
  if (held) ::ResumeThread(made.hThread);
  else ::TerminateProcess(made.hProcess, 1);
  ::CloseHandle(made.hThread), ::CloseHandle(made.hProcess);
  return held ? std::string() : windows_says("a program of the room's was not held in by the fence, and was not let run", error);
}

bool Fence::type(const std::string& row) {
  const std::string all = row + "\n";
  DWORD n = 0;
  for (std::size_t at = 0; at < all.size(); at += n)
    if (!_->to || !::WriteFile(_->to, all.data() + at, DWORD(all.size() - at), &n, nullptr)) return false;
  return true;
}

std::string Fence::read() {
  char bytes[4096];
  for (;;) {
    if (const std::size_t end = _->rest.find('\n'); end != std::string::npos) {
      std::string row = _->rest.substr(0, end);
      _->rest.erase(0, end + 1);
      if (!row.empty() && row.back() == '\r') row.pop_back();
      if (!row.empty()) return row;
      continue;
    }
    DWORD n = 0;
    if (!_->from || !::ReadFile(_->from, bytes, sizeof bytes, &n, nullptr) || n == 0) return {};
    _->rest.append(bytes, n);
  }
}

} // namespace terminal
