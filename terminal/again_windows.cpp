#include "again.hpp"
#include "place.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>

#include <format>

namespace terminal {

namespace {
std::wstring sign_of(unsigned long process) { return L"weaveros-again-" + std::to_wstring(process); }

/// This program's own words on its command line, but for those that brought it here.
std::wstring own_words() {
  int n = 0;
  wchar_t** all = ::CommandLineToArgvW(::GetCommandLineW(), &n);
  std::wstring out;
  for (int i = 1; all && i < n; ++i) {
    if (std::wstring(all[i]) == L"--again") ++i;
    else out += L" \"" + std::wstring(all[i]) + L"\"";
  }
  ::LocalFree(all);
  return out;
}
} // namespace

// ---- the one that is to come ----

Next::Next(double after) : _until(::GetTickCount64() + ULONGLONG(after * 1000)) {
  const unsigned long me = ::GetCurrentProcessId();
  _up = ::CreateEventW(nullptr, TRUE, FALSE, sign_of(me).c_str());
  // Where this one was started from, also when it was put aside since.
  std::wstring line = L"\"" + Place::here().file.wstring() + L"\"" + own_words() + L" --again " + std::to_wstring(me);
  STARTUPINFOW how{sizeof how};
  PROCESS_INFORMATION made{};
  if (!::CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &how, &made)) {
    _why = std::format("Windows would not start it: error {}", ::GetLastError());
    return;
  }
  ::AllowSetForegroundWindow(made.dwProcessId);
  ::CloseHandle(made.hThread);
  _process = made.hProcess;
}

Next::~Next() {
  if (_process && !_came) ::TerminateProcess(_process, 1);
  if (_process) ::CloseHandle(_process);
  if (_up) ::CloseHandle(_up);
}

Next::Is Next::look() {
  if (!_why.empty()) return Is::Failed;
  if (_came || ::WaitForSingleObject(_up, 0) == WAIT_OBJECT_0) return _came = true, Is::Up;
  if (::WaitForSingleObject(_process, 0) == WAIT_OBJECT_0) {
    DWORD code = 0;
    ::GetExitCodeProcess(_process, &code);
    return _why = std::format("it ended with {}", std::int64_t(std::int32_t(code))), Is::Failed;
  }
  if (::GetTickCount64() > _until) return _why = "it did not come up in time", Is::Failed;
  return Is::Opening;
}

// ---- the one before ----

Before::Before(unsigned long process) : _process(::OpenProcess(SYNCHRONIZE, FALSE, process)), _id(process) {}
Before::~Before() {
  if (_process) ::CloseHandle(_process);
}
void Before::i_am_up() {
  _until = ::GetTickCount64() + 5000;
  if (const HANDLE up = ::OpenEventW(EVENT_MODIFY_STATE, FALSE, sign_of(_id).c_str())) ::SetEvent(up), ::CloseHandle(up);
}
bool Before::gone() { return !_process || ::WaitForSingleObject(_process, 0) == WAIT_OBJECT_0 || (_until && ::GetTickCount64() > _until); }

} // namespace terminal
