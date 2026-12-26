// Windows' own dialog (approvals.hpp): a task dialog, brought to the front, with a notification beside it.

#include "approvals.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

#include <algorithm>
#include <fstream>
#include <utility>
#include <string_view>
#include <vector>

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

/// One page of the dialog: the first look, or the whole of the question. "More about it" and "Less", at its foot, turn from one to the
/// other in the same window, so that both ask about one request, and Enter is at Cancel on each. They are links and not the
/// fold that Windows has for this: once a person has opened that, the window keeps its height, and the other page's buttons are cut off.
struct Page {
  std::wstring instruction, content;
  std::vector<std::pair<int, std::wstring>> words;
  std::vector<TASKDIALOG_BUTTON> buttons;
  TASKDIALOGCONFIG config{};

  bool has(WPARAM id) const { return id == IDCANCEL || std::ranges::any_of(words, [&](const auto& b) { return WPARAM(b.first) == id; }); }
};

struct Shown {
  const Question* q = nullptr;
  const bool* stop = nullptr;
  const int* dropped = nullptr;
  std::mutex* m = nullptr;
  Page first, whole;
  Page* at = nullptr;
  ULONGLONG turned = 0; ///< when the page that is shown came up; before that, when it was asked for
  NOTIFYICONDATAW icon{};
  bool notified = false;
};

/// Milliseconds after a page came up in which no button is taken but Cancel: a click that was on its way, to what the window came over, or a second one where
/// "More about it" was, meets a button that has just come there. ask/sheet.hpp has the same for Linux.
constexpr ULONGLONG a_moment = 800;

/// Where a dialog has links, `<a` in what it says begins one, also in the words of whoever made what is asked about.
std::wstring no_links(const std::wstring& words) {
  std::wstring out;
  for (std::size_t i = 0; i < words.size(); ++i) {
    out += words[i];
    if (words[i] == L'<' && i + 1 < words.size() && std::wstring_view(L"aA/").find(words[i + 1]) != std::wstring_view::npos) out += L' ';
  }
  return out;
}

/// The words, with nothing in them that has no place in a line: the task dialog leaves the middle or the end of such a one out and
/// says "...", and whoever chose an address or a file's name could hide that part of it. Broken where one goes on, and what
/// goes on is set in, so that it begins nothing.
std::wstring whole_words(const std::wstring& words, bool large) {
  NONCLIENTMETRICSW all{};
  all.cbSize = sizeof all;
  const HDC dc = ::GetDC(nullptr);
  if (dc == nullptr || !::SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof all, &all, 0)) return words;
  if (large) all.lfMessageFont.lfHeight = all.lfMessageFont.lfHeight * 4 / 3;
  const HFONT font = ::CreateFontIndirectW(&all.lfMessageFont);
  const HGDIOBJ had = ::SelectObject(dc, font);
  const int room = ::MulDiv(440, ::GetDeviceCaps(dc, LOGPIXELSX), 96);
  std::wstring out;
  for (std::size_t at = 0; at < words.size();) {
    const std::size_t end = std::min(words.find_first_of(L" \n", at), words.size());
    std::wstring_view run(words.data() + at, end - at);
    for (int lines = 0; true; ++lines) {
      int fits = 0;
      SIZE size{};
      ::GetTextExtentExPointW(dc, run.data(), int(run.size()), room, &fits, nullptr, &size);
      if (std::size_t(fits) >= run.size() || fits < 2) break;
      const std::size_t sign = run.substr(0, std::size_t(fits)).find_last_of(L"/\\-_."), cut = sign == run.npos || sign < std::size_t(fits) / 2 ? std::size_t(fits) : sign + 1;
      out.append(run.substr(0, cut)).append(L"\n      ");
      run.remove_prefix(cut);
      if (constexpr std::size_t last = 60; lines == 3 && run.size() > 3 * last) { // the buttons have to be on the screen
        out.append(L"[" + std::to_wstring(run.size() - last) + L" letters are left out here]\n      ");
        run.remove_prefix(run.size() - last);
      }
    }
    out.append(run);
    if (end < words.size()) out += words[end];
    at = end + 1;
  }
  ::SelectObject(dc, had), ::DeleteObject(font), ::ReleaseDC(nullptr, dc);
  return out;
}

/// The whole is higher than the first look, and its buttons are at its end.
void keep_on_screen(HWND hwnd) {
  RECT r{};
  MONITORINFO screen{sizeof screen};
  if (!::GetWindowRect(hwnd, &r) || !::GetMonitorInfoW(::MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &screen)) return;
  const LONG y = std::max(screen.rcWork.top, std::min(r.top, screen.rcWork.bottom - (r.bottom - r.top)));
  if (y != r.top) ::SetWindowPos(hwnd, nullptr, r.left, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

HRESULT CALLBACK on_dialog(HWND hwnd, UINT what, WPARAM w, LPARAM, LONG_PTR data) {
  auto* shown = reinterpret_cast<Shown*>(data);
  if (what == TDN_CREATED) {
    shown->turned = ::GetTickCount64();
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
    wcsncpy_s(icon.szTip, L"WeaverOS asks you", _TRUNCATE);
    wcsncpy_s(icon.szInfoTitle, L"WeaverOS asks you", _TRUNCATE);
    wcsncpy_s(icon.szInfo, wide(shown->q->notify).c_str(), _TRUNCATE);
    shown->notified = ::Shell_NotifyIconW(NIM_ADD, &icon) != FALSE;
  } else if (what == TDN_DESTROYED) {
    if (shown->notified) ::Shell_NotifyIconW(NIM_DELETE, &shown->icon), shown->notified = false;
  } else if (what == TDN_HYPERLINK_CLICKED) {
    shown->at = shown->at == &shown->first ? &shown->whole : &shown->first;
    shown->turned = ::GetTickCount64();
    ::PostMessageW(hwnd, TDM_NAVIGATE_PAGE, 0, reinterpret_cast<LPARAM>(&shown->at->config)); // once this click is done with
  } else if (what == TDN_NAVIGATED) {
    shown->turned = ::GetTickCount64();
    keep_on_screen(hwnd);
  } else if (what == TDN_BUTTON_CLICKED) {
    if (!shown->at->has(w)) return S_FALSE; // no button that stands there
    if (w != IDCANCEL && ::GetTickCount64() - shown->turned < a_moment) return S_FALSE;
  } else if (what == TDN_TIMER) {
    // The session is ending or handing over, or it was decided as root: the dialog closes, and nothing is decided.
    std::lock_guard lock(*shown->m);
    if (*shown->stop || *shown->dropped == shown->q->id) ::PostMessageW(hwnd, WM_CLOSE, 0, 0);
  }
  return S_OK;
}

} // namespace

const bool Asker::tells_programs = false;

Choice Asker::show(const Question& q) {
  static const std::wstring title = L"WeaverOS asks you";
  const TaskDialogFn dialog = task_dialog();
  if (dialog == nullptr) {
    // No task dialog here: a message box, which has no third choice, and one page.
    const std::wstring choices = q.seed ? L"\n\nYes: do it.  No or Cancel: not now."
                               : q.first ? L"\n\nYes: " + wide(q.first.yes) + L"\nNo: " + wide(q.first.no) + L"\nCancel: later."
                                         : L"\n\nYes: allow this build.  No: deny.  Cancel: later.";
    const std::wstring text = (q.first ? wide(q.first.bold) + L"\n\n" + wide(q.first.plain) : wide(q.instruction) + L"\n\n" + wide(q.content)) + choices;
    const int got = ::MessageBoxW(nullptr, text.c_str(), title.c_str(),
                                  MB_YESNOCANCEL | MB_DEFBUTTON3 | MB_ICONQUESTION | MB_TOPMOST | MB_SETFOREGROUND);
    if (got == IDYES) return Choice::AllowBuild;
    if (got == IDNO) return choice_of(buttons_of(q, bool(q.first)).back().id, q.seed);
    return Choice::NotNow;
  }

  Shown shown;
  shown.q = &q;
  shown.stop = &_stop;
  shown.dropped = &_dropped;
  shown.m = &_m;
  const auto lay_out = [&](Page& page, bool first) {
    page.instruction = whole_words(wide(first ? q.first.bold : q.instruction), true);
    page.content = whole_words(wide(first ? q.first.plain : q.content), false);
    if (q.first) page.content = no_links(page.content);
    for (const Button& b : buttons_of(q, first)) page.words.emplace_back(b.id, wide(b.words));
    for (const auto& [id, words] : page.words) page.buttons.push_back({id, words.c_str()});
    TASKDIALOGCONFIG& config = page.config;
    config.cbSize = sizeof config;
    config.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_CALLBACK_TIMER | TDF_SIZE_TO_CONTENT;
    config.pszWindowTitle = title.c_str();
    config.pszMainIcon = first && q.first.warns ? TD_WARNING_ICON : TD_SHIELD_ICON;
    config.pszMainInstruction = page.instruction.c_str();
    config.pszContent = page.content.c_str();
    if (q.first) {
      config.dwFlags |= TDF_ENABLE_HYPERLINKS;
      config.pszFooter = first ? L"<a id=\"more\">More about it</a>" : L"<a id=\"less\">Less</a>";
    }
    config.cButtons = UINT(page.buttons.size());
    config.pButtons = page.buttons.data();
    config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    config.nDefaultButton = IDCANCEL; // decides nothing (approvals.hpp)
    config.pfCallback = on_dialog;
    config.lpCallbackData = reinterpret_cast<LONG_PTR>(&shown);
  };
  lay_out(shown.whole, false);
  if (q.first) lay_out(shown.first, true);
  shown.at = q.first ? &shown.first : &shown.whole;
  int pressed = 0;
  if (FAILED(dialog(&shown.at->config, &pressed, nullptr, nullptr))) return Choice::NotNow;
  return choice_of(pressed, q.seed);
}

} // namespace living
