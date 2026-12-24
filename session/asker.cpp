// The person asked, by the session's own code: a task dialog shown on a thread of the session's
// own, one at a time, brought to the front, with a notification beside it (approvals.hpp).

#include "approvals.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

#include <atomic>
#include <chrono>
#include <fstream>
#include <sstream>
#include <utility>

namespace living {

namespace {

namespace fs = std::filesystem;

std::wstring wide(const std::string& s) {
  if (s.empty()) return {};
  const int n = ::MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
  std::wstring out(std::size_t(n), L'\0');
  ::MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), out.data(), n);
  return out;
}

using TaskDialogFn = HRESULT(WINAPI*)(const TASKDIALOGCONFIG*, int*, int*, BOOL*);

/// Common Controls 6, which has the task dialog, for this thread: the core is a library, and the
/// launcher's manifest may not ask for it, so a context of the dialog's own is made and kept.
TaskDialogFn task_dialog() {
  static const TaskDialogFn fn = []() -> TaskDialogFn {
    wchar_t temp[MAX_PATH];
    if (::GetTempPathW(MAX_PATH, temp) == 0) return nullptr;
    const fs::path manifest = fs::path(temp) / L"living-session-comctl6.manifest";
    {
      std::ofstream out(manifest, std::ios::binary | std::ios::trunc);
      out << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
             "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\">\n"
             "<dependency><dependentAssembly><assemblyIdentity type=\"win32\" "
             "name=\"Microsoft.Windows.Common-Controls\" version=\"6.0.0.0\" "
             "processorArchitecture=\"*\" publicKeyToken=\"6595b64144ccf1df\" language=\"*\"/>"
             "</dependentAssembly></dependency>\n</assembly>\n";
    }
    const std::wstring source = manifest.wstring();
    ACTCTXW ctx{};
    ctx.cbSize = sizeof ctx;
    ctx.lpSource = source.c_str();
    const HANDLE handle = ::CreateActCtxW(&ctx);
    if (handle == INVALID_HANDLE_VALUE) return nullptr;
    ULONG_PTR cookie = 0;
    if (!::ActivateActCtx(handle, &cookie)) return nullptr;
    const HMODULE comctl = ::LoadLibraryW(L"comctl32.dll");
    ::DeactivateActCtx(0, cookie);
    if (comctl == nullptr) return nullptr;
    return reinterpret_cast<TaskDialogFn>(::GetProcAddress(comctl, "TaskDialogIndirect"));
  }();
  return fn;
}

struct Shown {
  const Question* q = nullptr;
  const bool* stop = nullptr;
  const int* dropped = nullptr;
  std::mutex* m = nullptr;
  NOTIFYICONDATAW icon{};
  bool notified = false;
};

HRESULT CALLBACK on_dialog(HWND hwnd, UINT what, WPARAM, LPARAM, LONG_PTR data) {
  auto* shown = reinterpret_cast<Shown*>(data);
  if (what == TDN_CREATED) {
    // To the front, and said beside the clock: the person may be looking at something else.
    ::SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    ::SetForegroundWindow(hwnd);
    FLASHWINFO flash{sizeof flash, hwnd, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0};
    ::FlashWindowEx(&flash);
    NOTIFYICONDATAW& icon = shown->icon;
    icon.cbSize = sizeof icon;
    icon.hWnd = hwnd;
    icon.uID = 1;
    icon.uFlags = NIF_ICON | NIF_TIP | NIF_INFO;
    icon.hIcon = ::LoadIconW(nullptr, MAKEINTRESOURCEW(32514)); // IDI_QUESTION
    icon.dwInfoFlags = NIIF_INFO;
    wcsncpy_s(icon.szTip, L"The living session asks you", _TRUNCATE);
    wcsncpy_s(icon.szInfoTitle, L"The living session asks you", _TRUNCATE);
    wcsncpy_s(icon.szInfo, wide(shown->q->notify).c_str(), _TRUNCATE);
    shown->notified = ::Shell_NotifyIconW(NIM_ADD, &icon) != FALSE;
  } else if (what == TDN_DESTROYED) {
    if (shown->notified) ::Shell_NotifyIconW(NIM_DELETE, &shown->icon), shown->notified = false;
  } else if (what == TDN_TIMER) {
    // The session is ending or handing over, or it was decided as root: the dialog closes, and nothing is decided.
    std::lock_guard lock(*shown->m);
    if (*shown->stop || *shown->dropped == shown->q->id) ::PostMessageW(hwnd, WM_CLOSE, 0, 0);
  }
  return S_OK;
}

} // namespace

Asker::Asker(fs::path answer_file)
    : _answer_file(std::move(answer_file)), _worker([this] { work(); }) {}

Asker::~Asker() {
  {
    std::lock_guard lock(_m);
    _stop = true;
  }
  _cv.notify_all();
  if (_worker.joinable()) _worker.join();
}

void Asker::ask(Question q) {
  {
    std::lock_guard lock(_m);
    _queue.push_back(std::move(q));
  }
  _cv.notify_all();
}

std::vector<Answer> Asker::answers() {
  std::lock_guard lock(_m);
  return std::exchange(_answered, {});
}

bool Asker::asking(int id) {
  std::lock_guard lock(_m);
  if (_showing == id) return true;
  for (const Question& q : _queue)
    if (q.id == id) return true;
  return false;
}

int Asker::before(int id) {
  std::lock_guard lock(_m);
  for (std::size_t i = 0; i < _queue.size(); ++i)
    if (_queue[i].id == id) return int(i) + (_showing != 0 ? 1 : 0);
  return 0;
}

void Asker::drop(int id) {
  std::lock_guard lock(_m);
  std::erase_if(_queue, [&](const Question& q) { return q.id == id; });
  if (_showing == id) _dropped = id;
}

void Asker::work() {
  std::unique_lock lock(_m);
  for (;;) {
    _cv.wait(lock, [&] { return _stop || !_queue.empty(); });
    if (_stop) return;
    const Question q = std::move(_queue.front());
    _queue.pop_front();
    _showing = q.id;
    lock.unlock();
    const Choice c = _answer_file.empty() ? show(q) : from_file(q);
    lock.lock();
    _showing = 0;
    if (_stop) return; // closed by the session's end: not an answer
    if (_dropped == q.id) continue;
    _answered.push_back({q.id, c});
  }
}

Choice Asker::show(const Question& q) {
  const std::wstring title = L"The living session asks you";
  const std::wstring instruction = wide(q.instruction), content = wide(q.content);
  const TaskDialogFn dialog = task_dialog();
  if (dialog == nullptr) {
    // No task dialog here: a message box, which has no third choice.
    const std::wstring choices = q.seed ? L"\n\nYes: do it.  No or Cancel: not now."
                                        : L"\n\nYes: allow this build.  No: deny.  Cancel: later.";
    const std::wstring text = instruction + L"\n\n" + content + choices;
    const int got = ::MessageBoxW(nullptr, text.c_str(), title.c_str(),
                                  MB_YESNOCANCEL | MB_DEFBUTTON3 | MB_ICONQUESTION | MB_TOPMOST | MB_SETFOREGROUND);
    if (got == IDYES) return Choice::AllowBuild;
    if (got == IDNO && !q.seed) return Choice::Deny;
    return Choice::NotNow;
  }
  std::vector<TASKDIALOG_BUTTON> buttons;
  const std::wstring allow =
      !q.allow.empty() ? wide(q.allow)
      : q.seed ? L"Allow them\nEach build that runs now, as it is; a rebuild asks again"
             : L"Allow this build\nThis build only: a rebuild asks again";
  const std::wstring rebuilds = wide(q.rebuilds);
  const std::wstring no =
      q.seed ? L"Not now\nNothing is recorded"
      : !q.deny.empty() ? L"Deny\n" + wide(q.deny)
             : L"Deny\nRefused now and after restarts, until you lift it as root";
  buttons.push_back({allow_build, allow.c_str()});
  if (!q.seed && !rebuilds.empty()) buttons.push_back({allow_rebuilds, rebuilds.c_str()});
  buttons.push_back({deny, no.c_str()});

  Shown shown;
  shown.q = &q;
  shown.stop = &_stop;
  shown.dropped = &_dropped;
  shown.m = &_m;
  TASKDIALOGCONFIG config{};
  config.cbSize = sizeof config;
  config.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_CALLBACK_TIMER |
                   TDF_SIZE_TO_CONTENT;
  config.pszWindowTitle = title.c_str();
  config.pszMainIcon = TD_SHIELD_ICON;
  config.pszMainInstruction = instruction.c_str();
  config.pszContent = content.c_str();
  config.cButtons = UINT(buttons.size());
  config.pButtons = buttons.data();
  config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
  config.nDefaultButton = IDCANCEL; // decides nothing (approvals.hpp)
  config.pfCallback = on_dialog;
  config.lpCallbackData = reinterpret_cast<LONG_PTR>(&shown);
  int pressed = 0;
  if (FAILED(dialog(&config, &pressed, nullptr, nullptr))) return Choice::NotNow;
  return choice_of(pressed, q.seed);
}

Choice Asker::from_file(const Question& q) {
  {
    std::ofstream(fs::path(_answer_file.native() + L".asked"), std::ios::binary | std::ios::app)
        << q.id << ' ' << q.key << '\n';
  }
  for (;;) {
    {
      std::lock_guard lock(_m);
      if (_stop || _dropped == q.id) return Choice::NotNow;
    }
    std::ifstream in(_answer_file, std::ios::binary);
    std::string line;
    for (std::size_t n = 0; std::getline(in, line); ++n) {
      std::istringstream words(line);
      std::string who, what;
      words >> who >> what;
      std::lock_guard lock(_m);
      if (_used.contains(n) || (who != q.key && who != std::to_string(q.id))) continue;
      const Choice c = what == "allow"      ? Choice::AllowBuild
                       : what == "rebuilds" ? Choice::AllowRebuilds
                       : what == "deny"     ? Choice::Deny
                                            : Choice::NotNow;
      _used.insert(n);
      return c;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
}

} // namespace living
