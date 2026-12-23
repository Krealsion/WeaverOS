// weaveros-root.exe: root's window. The terminal has Windows start it with higher rights, which Windows'
// own prompt asks about; so no program without them can press keys in it, or say anything to it. It lies
// over the terminal, says what is typed to the session through one pipe (session/root_pipe.hpp), and shows
// what the session says a line would do. It decides nothing and knows no command.
//
// It is one file that loads nothing from its own folder, which anybody running as you can write in: its
// C++ library is built in, Windows is told at its making to look for libraries in System32 alone, and it
// reads no file and writes none.
//
//   weaveros-root --pipe <name> --session <process> --over <window> [--told <file>]
//
// `--told` is for a check: what the window shows is written there. With higher rights it does nothing.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>

#include <wtsapi32.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

using std::string;
using std::wstring;

constexpr std::size_t most_entries = 2000, most_line = 8000, most_message = 64 * 1024;
constexpr COLORREF ground = RGB(38, 12, 14), edge = RGB(235, 70, 60), ink = RGB(240, 232, 230), faint = RGB(176, 150, 148), warn = RGB(255, 190, 90), good = RGB(150, 210, 255);

string narrow(const wstring& w) {
  string s(w.size() * 3, '\0');
  s.resize(std::size_t(std::max(0, WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr))));
  return s;
}
wstring wide(const string& s) {
  wstring w(s.size(), L'\0');
  w.resize(std::size_t(std::max(0, MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size())))));
  return w;
}
/// With nothing in it that hides, turns round or moves what stands beside it.
wstring harmless(wstring w) {
  for (wchar_t& c : w)
    if ((c < 32 && c != L'\n') || (c >= 0x7f && c < 0xa0) || (c >= 0x200b && c <= 0x200f) || (c >= 0x2028 && c <= 0x202e) || (c >= 0x2060 && c <= 0x206f) || c == 0xfeff) c = L'\u00b7';
  return w;
}
bool elevated() {
  HANDLE t = nullptr;
  TOKEN_ELEVATION e{};
  DWORD n = 0;
  if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) (void)GetTokenInformation(t, TokenElevation, &e, sizeof e, &n), CloseHandle(t);
  return e.TokenIsElevated != 0;
}

struct Entry {
  string kind;
  wstring words;
};

struct {
  HANDLE pipe = INVALID_HANDLE_VALUE;
  std::mutex m; // the two below
  std::deque<string> came;
  bool cut = false;

  HWND window = nullptr, over = nullptr;
  wstring letters, home, trouble;
  std::vector<Entry> entries;
  int back = 0; ///< how many entries it is scrolled back

  wstring line;
  std::size_t caret = 0;
  std::vector<wstring> before; ///< lines entered
  std::size_t at = 0;
  unsigned long long asked = 0;       ///< the number of the line that is typed now
  string row_of, row_id;              ///< which line the row below is about, and the row's own number
  bool acts = false, changed = false; ///< `changed`: by itself, so the next Enter only says that it was seen
  wstring does, left;

  bool was_down[256] = {};
  bool escaping = false;  ///< Escape is down; it closes this as it comes up
  ULONGLONG leaving = 0;  ///< the session has closed root: this goes once no key is down
  ULONGLONG up_at = 0;
  FILE* told = nullptr;
  wstring told_file;
  string last_told;
} g;

// ---- the pipe ----

bool write(const string& words) {
  DWORD n = 0;
  return g.pipe != INVALID_HANDLE_VALUE && WriteFile(g.pipe, words.data(), DWORD(std::min(words.size(), most_message)), &n, nullptr);
}

void listen() {
  std::vector<char> b(most_message);
  for (;;) {
    DWORD waits = 0, n = 0;
    bool ok = PeekNamedPipe(g.pipe, nullptr, 0, nullptr, &waits, nullptr) != FALSE;
    if (ok && waits == 0) {
      Sleep(8);
      continue;
    }
    ok = ok && ReadFile(g.pipe, b.data(), DWORD(b.size()), &n, nullptr);
    {
      std::lock_guard lock(g.m);
      if (ok) g.came.emplace_back(b.data(), n);
      else g.cut = true;
    }
    PostMessageW(g.window, WM_APP, 0, 0); // it carries nothing: what came is taken from where it is kept
    if (!ok) return;
  }
}

void add(string kind, const wstring& words) {
  g.entries.push_back({std::move(kind), harmless(words)});
  if (g.entries.size() > most_entries) g.entries.erase(g.entries.begin());
  g.back = 0;
}

void ask() {
  g.acts = false, g.changed = false;
  (void)write("line " + std::to_string(++g.asked) + "\n" + narrow(g.line));
}

void close(const char* why) {
  (void)write(string("closed\n") + why);
  DestroyWindow(g.window);
}

void take(const string& message) {
  const std::size_t end = std::min(message.find('\n'), message.size());
  const string head = message.substr(0, end), body = end < message.size() ? message.substr(end + 1) : "";
  if (head.starts_with("letters ")) {
    g.letters = harmless(wide(head.substr(8))), g.home = harmless(wide(body));
    return ask();
  }
  if (head.starts_with("say ")) return add(head.substr(4), wide(body));
  if (head.starts_with("bye")) return void(g.leaving = GetTickCount64());
  if (head.starts_with("row ")) {
    const std::size_t a = head.find(' ', 4), b = head.find(' ', a + 1);
    if (a == string::npos || b == string::npos) return;
    const string of = head.substr(4, a - 4);
    const std::size_t cut = std::min(body.find('\x1e'), body.size());
    const wstring does = harmless(wide(body.substr(0, cut)));
    if (of == "again") {
      if (g.row_of != std::to_string(g.asked)) return; // of a line that is typed on already
      g.changed = does != g.does;
    } else g.row_of = of, g.changed = false;
    g.row_id = head.substr(a + 1, b - a - 1), g.acts = head.substr(b + 1) == "1", g.does = does;
    g.left = cut < body.size() ? harmless(wide(body.substr(cut + 1))) : L"";
  }
}

// ---- what is typed ----

void changed_line() {
  if (g.line.size() > most_line) g.line.resize(most_line);
  g.caret = std::min(g.caret, g.line.size());
  ask();
}
std::size_t left_of(std::size_t i) { return i == 0 ? 0 : i - (i > 1 && IS_LOW_SURROGATE(g.line[i - 1]) ? 2 : 1); }
std::size_t right_of(std::size_t i) { return i >= g.line.size() ? i : i + (i + 1 < g.line.size() && IS_HIGH_SURROGATE(g.line[i]) ? 2 : 1); }

void insert(wstring words) {
  for (wchar_t& c : words)
    if (c == L'\r' || c == L'\n' || c == L'\t') c = L' '; // a pasted block is one line, and enters nothing
  g.line.insert(g.caret, words), g.caret += words.size();
  changed_line();
}

void enter() {
  // Not before a person could have read it; and only what is shown, of the line that is there.
  if (GetTickCount64() - g.up_at < 500 || g.row_of != std::to_string(g.asked)) return;
  if (g.changed) return void(g.changed = false); // they have seen it now
  if (!g.acts) return void(MessageBeep(MB_ICONWARNING));
  (void)write("enter " + g.row_id);
  if (g.before.empty() || g.before.back() != g.line) g.before.push_back(g.line);
  g.at = g.before.size(), g.line.clear(), g.caret = 0;
  ask();
}

void key(WPARAM k) {
  const bool ctrl = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0;
  switch (k) {
  case VK_ESCAPE: return void(g.escaping = true);
  case VK_RETURN: return enter();
  case VK_BACK:
    if (g.caret > 0) {
      const std::size_t from = left_of(g.caret);
      g.line.erase(from, g.caret - from), g.caret = from, changed_line();
    }
    return;
  case VK_DELETE: return void((g.line.erase(g.caret, right_of(g.caret) - g.caret), changed_line()));
  case VK_LEFT: return void(g.caret = left_of(g.caret));
  case VK_RIGHT: return void(g.caret = right_of(g.caret));
  case VK_HOME: return void(g.caret = 0);
  case VK_END: return void(g.caret = g.line.size());
  case VK_UP:
  case VK_DOWN: {
    const std::size_t to = k == VK_UP ? (g.at > 0 ? g.at - 1 : 0) : std::min(g.at + 1, g.before.size());
    if (g.before.empty() || to == g.at) return;
    g.at = to, g.line = to < g.before.size() ? g.before[to] : L"", g.caret = g.line.size();
    return changed_line();
  }
  case VK_PRIOR: return void(g.back = std::min(g.back + 5, std::max(0, int(g.entries.size()) - 1)));
  case VK_NEXT: return void(g.back = std::max(0, g.back - 5));
  case 'V':
    if (ctrl && OpenClipboard(g.window)) {
      if (const HANDLE h = GetClipboardData(CF_UNICODETEXT))
        if (const auto* w = static_cast<const wchar_t*>(GlobalLock(h))) insert(wstring(w, wcsnlen(w, most_line))), GlobalUnlock(h);
      CloseClipboard();
    }
    return;
  }
}

// ---- what is drawn ----

int sized(int n) { return MulDiv(n, int(GetDpiForWindow(g.window)), 96); }

struct Pen {
  HDC d;
  HFONT font(int size, bool bold = false) const {
    return CreateFontW(-sized(size), 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
  }
  /// Its height; drawn when `show`.
  int text(const wstring& w, RECT r, HFONT f, COLORREF c, bool show = true, UINT how = DT_WORDBREAK) const {
    const HGDIOBJ was = SelectObject(d, f);
    SetTextColor(d, c);
    RECT need = r;
    DrawTextW(d, w.empty() ? L" " : w.c_str(), -1, &need, how | DT_NOPREFIX | DT_EXPANDTABS | DT_CALCRECT);
    if (show) DrawTextW(d, w.c_str(), -1, &r, how | DT_NOPREFIX | DT_EXPANDTABS);
    SelectObject(d, was);
    return need.bottom - need.top;
  }
};

wstring prompt() { return L"root > "; }

void draw(HDC to, const RECT& all) {
  const HDC d = CreateCompatibleDC(to);
  const HBITMAP picture = CreateCompatibleBitmap(to, all.right, all.bottom);
  const HGDIOBJ was = SelectObject(d, picture);
  const HBRUSH back = CreateSolidBrush(ground), line = CreateSolidBrush(edge);
  FillRect(d, &all, line);
  RECT inner{sized(3), sized(3), all.right - sized(3), all.bottom - sized(3)};
  FillRect(d, &inner, back);
  SetBkMode(d, TRANSPARENT);
  const Pen pen{d};
  const HFONT big = pen.font(26, true), usual = pen.font(16), small = pen.font(13);
  const int x = sized(16), right = all.right - sized(16);

  int y = sized(10);
  const wstring who = g.trouble.empty() ? L"ROOT   " + g.letters : L"ROOT IS NOT OPEN";
  y += pen.text(who, {x, y, right, all.bottom}, big, edge);
  const wstring about = g.trouble.empty() ? L"The terminal shows the same four letters. If it does not, or you did not ask for this, press Escape.   " + g.home : g.trouble + L"   Escape closes this.";
  y += pen.text(about, {x, y, right, all.bottom}, small, faint) + sized(6);

  // From below: what is left out of the row, the row, the line; and above them what was said.
  int bottom = all.bottom - sized(10);
  const bool shown = g.row_of == std::to_string(g.asked);
  if (g.trouble.empty()) {
    const auto up = [&](const wstring& w, HFONT f, COLORREF c) {
      if (w.empty()) return;
      const int tall = std::min(pen.text(w, {x, 0, right, 0}, f, c, false), sized(160));
      bottom -= tall;
      pen.text(w, {x, bottom, right, bottom + tall}, f, c);
    };
    up(shown ? g.left : L"", small, faint);
    up(!shown ? L"\u2026" : g.does.empty() ? L"What a line will do stands here before you press Enter. `help` says what there is." : (g.changed ? L"CHANGED, press Enter once to say that you saw it:  " : L"") + g.does,
       usual, !shown || g.does.empty() ? faint : g.changed ? warn : g.acts ? ink : warn);
    bottom -= sized(6);
    const wstring typed = prompt() + g.line;
    up(typed, usual, good);
    // The caret, where the text before it ends: drawn as that text with a bar behind it.
    if (GetForegroundWindow() == g.window || g.told_file.size()) {
      const HGDIOBJ f = SelectObject(d, usual);
      SIZE one{};
      const wstring until = prompt() + g.line.substr(0, g.caret);
      GetTextExtentPoint32W(d, until.c_str(), int(until.size()), &one);
      if (one.cx < right - x) {
        RECT bar{x + one.cx, bottom, x + one.cx + sized(2), bottom + sized(19)};
        FillRect(d, &bar, line);
      }
      SelectObject(d, f);
    }
    bottom -= sized(8);
  }
  IntersectClipRect(d, inner.left, y, inner.right, bottom);
  for (int i = int(g.entries.size()) - 1 - g.back; i >= 0 && bottom > y; --i) {
    const Entry& e = g.entries[std::size_t(i)];
    const COLORREF c = e.kind == "did" ? good : e.kind == "trouble" ? warn : e.kind == "tap" ? faint : ink;
    const wstring w = e.kind == "did" ? prompt() + e.words : e.words;
    bottom -= pen.text(w, {x, 0, right, 0}, usual, c, false);
    pen.text(w, {x, bottom, right, bottom + 32000}, usual, c);
    if (e.kind == "did") bottom -= sized(6);
  }
  SelectClipRgn(d, nullptr);
  BitBlt(to, 0, 0, all.right, all.bottom, d, 0, 0, SRCCOPY);
  for (HGDIOBJ o : {HGDIOBJ(big), HGDIOBJ(usual), HGDIOBJ(small), HGDIOBJ(back), HGDIOBJ(line)}) DeleteObject(o);
  SelectObject(d, was), DeleteObject(picture), DeleteDC(d);
}

void write_told() {
  if (g.told_file.empty()) return;
  const auto quoted = [](const wstring& w) {
    string out = "\"";
    for (const char c : narrow(w)) {
      if (c == '"' || c == '\\') out += '\\', out += c;
      else if (std::uint8_t(c) < 32) out += c == '\n' ? "\\n" : " ";
      else out += c;
    }
    return out + "\"";
  };
  wstring said;
  for (const Entry& e : g.entries) said += wide(e.kind) + L": " + e.words + L"\n";
  const bool shown = g.row_of == std::to_string(g.asked);
  const string now = "{\"letters\": " + quoted(g.letters) + ", \"line\": " + quoted(g.line) + ", \"row\": " + quoted(shown ? g.does : L"") + ", \"left\": " + quoted(g.left) + ", \"acts\": " + (shown && g.acts ? "true" : "false") +
                     ", \"changed\": " + (g.changed ? "true" : "false") + ", \"trouble\": " + quoted(g.trouble) + ", \"said\": " + quoted(said) + "}";
  if (now == g.last_told) return;
  const wstring beside = g.told_file + L".new";
  if (FILE* f = _wfopen(beside.c_str(), L"wb")) {
    fwrite(now.data(), 1, now.size(), f), fclose(f);
    if (MoveFileExW(beside.c_str(), g.told_file.c_str(), MOVEFILE_REPLACE_EXISTING)) g.last_told = now;
  }
}

void lie_over() {
  RECT r{};
  if (g.over && GetWindowRect(g.over, &r)) {
    RECT now{};
    GetWindowRect(g.window, &now);
    if (!EqualRect(&r, &now)) SetWindowPos(g.window, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE);
  }
}

LRESULT CALLBACK on(HWND w, UINT m, WPARAM a, LPARAM b) {
  switch (m) {
  case WM_KEYDOWN:
    // A key that was down already when this came up is no key pressed here; nor does one that is held enter anything.
    if (a == VK_RETURN && (b & (1 << 30))) return 0;
    key(a);
    break;
  case WM_KEYUP:
    // Not as it goes down: the terminal is in front the moment this is gone, and a key that is still down
    // then would be the terminal's, which Escape puts away. It closes this and nothing else.
    if (a == VK_ESCAPE && g.escaping) return close("Escape was pressed"), 0;
    return 0;
  case WM_KILLFOCUS: g.escaping = false; break;
  case WM_CHAR:
    if (a >= 32 && a != 127) insert(wstring(1, wchar_t(a)));
    break;
  case WM_MOUSEWHEEL: g.back = std::clamp(g.back + (GET_WHEEL_DELTA_WPARAM(a) > 0 ? 2 : -2), 0, std::max(0, int(g.entries.size()) - 1)); break;
  case WM_TIMER:
    // The same for the Enter that closed root: it is let go of first, or a second is waited for that.
    if (g.leaving && ((GetAsyncKeyState(VK_RETURN) >= 0 && GetAsyncKeyState(VK_ESCAPE) >= 0) || GetTickCount64() - g.leaving > 1000)) return DestroyWindow(w), 0;
    if (g.over && (!IsWindow(g.over) || !IsWindowVisible(g.over) || IsIconic(g.over))) return close("the terminal was put away"), 0;
    lie_over();
    return write_told(), 0;
  case WM_APP: {
    std::deque<string> now;
    bool cut = false;
    {
      std::lock_guard lock(g.m);
      now.swap(g.came), cut = g.cut;
    }
    for (const string& each : now) {
      take(each);
      if (!IsWindow(w)) return 0;
    }
    if (cut && g.letters.empty()) g.trouble = L"The session would not let this in. `log --of root` in the terminal says why.";
    else if (cut && !g.leaving) g.leaving = GetTickCount64();
    break;
  }
  case WM_WTSSESSION_CHANGE:
    if (a == WTS_SESSION_LOCK || a == WTS_SESSION_LOGOFF || a == WTS_CONSOLE_DISCONNECT || a == WTS_REMOTE_DISCONNECT) return close("the screen was locked, or its person went"), 0;
    return 0;
  case WM_ENDSESSION:
  case WM_CLOSE: return close("its window was closed"), 0;
  case WM_ERASEBKGND: return 1;
  case WM_PAINT: {
    PAINTSTRUCT p;
    RECT r{};
    const HDC d = BeginPaint(w, &p);
    GetClientRect(w, &r);
    draw(d, r);
    EndPaint(w, &p);
    return 0;
  }
  case WM_DESTROY: PostQuitMessage(0); return 0;
  default: return DefWindowProcW(w, m, a, b);
  }
  if (IsWindow(w)) InvalidateRect(w, nullptr, FALSE), write_told();
  return 0;
}

wstring file_of(DWORD process) {
  wchar_t f[2000];
  DWORD n = 2000;
  const HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process);
  const wstring out = p && QueryFullProcessImageNameW(p, 0, f, &n) ? wstring(f, n) : L"";
  if (p) CloseHandle(p);
  return out;
}

} // namespace

int WINAPI wWinMain(HINSTANCE self, HINSTANCE, PWSTR, int) {
  SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  wstring pipe;
  unsigned long session = 0;
  for (int i = 1; i + 1 < __argc; i += 2) {
    const wstring what = __wargv[i], is = __wargv[i + 1];
    if (what == L"--pipe") pipe = is;
    else if (what == L"--session") session = wcstoul(is.c_str(), nullptr, 10);
    else if (what == L"--over") g.over = reinterpret_cast<HWND>(wcstoull(is.c_str(), nullptr, 10));
    else if (what == L"--told" && !elevated()) g.told_file = is; // it writes nothing anywhere for a program with fewer rights
  }
  if (!pipe.starts_with(L"\\\\.\\pipe\\weaveros-root-") || session == 0)
    return MessageBoxW(nullptr, L"This is root's window of WeaverOS. The terminal opens it: type `root` there.", L"WeaverOS", MB_OK | MB_ICONINFORMATION), 2;

  // Seen from the other end it may be told who this is, and nothing can be done with it.
  g.pipe = CreateFileW(pipe.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
  const DWORD bad = GetLastError();
  ULONG server = 0;
  if (g.pipe == INVALID_HANDLE_VALUE) g.trouble = L"The session has no such way in any more (Windows' error " + std::to_wstring(bad) + L"). Type `root` in the terminal again.";
  else if (!GetNamedPipeServerProcessId(g.pipe, &server) || server != session) g.trouble = L"That pipe is not the session's, but process " + std::to_wstring(server) + L"'s: nothing was said to it.";
  else if (const wstring file = file_of(server); !file.ends_with(L"\\living-session.exe")) g.trouble = L"That pipe is not a session's, but that of " + harmless(file) + L": nothing was said to it.";

  WNDCLASSW c{};
  c.lpfnWndProc = on, c.hInstance = self, c.lpszClassName = L"weaveros-root", c.hCursor = LoadCursorW(nullptr, IDC_IBEAM);
  RegisterClassW(&c);
  RECT r{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) * 2 / 5};
  if (g.over) GetWindowRect(g.over, &r);
  g.window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, c.lpszClassName, L"WeaverOS root", WS_POPUP, r.left, r.top, r.right - r.left, r.bottom - r.top, nullptr, nullptr, self, nullptr);
  if (!g.window) return 1;
  (void)WTSRegisterSessionNotification(g.window, NOTIFY_FOR_THIS_SESSION);
  for (int i = 0; i < 256; ++i) g.was_down[i] = GetAsyncKeyState(i) < 0;
  g.up_at = GetTickCount64();
  SetTimer(g.window, 1, 100, nullptr);
  if (g.trouble.empty()) {
    DWORD whole = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(g.pipe, &whole, nullptr, nullptr);
    if (write("hello")) std::thread(listen).detach();
    else g.trouble = L"The session closed the way in.";
  }
  ShowWindow(g.window, SW_SHOW), SetForegroundWindow(g.window);
  write_told();

  MSG m;
  while (GetMessageW(&m, nullptr, 0, 0) > 0) {
    if (m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN) {
      bool& down = g.was_down[m.wParam & 255];
      if (down && (m.lParam & (1 << 30))) continue; // held since before this came up: nothing of it is taken, its letters neither
      down = false;
    } else if (m.message == WM_KEYUP) g.was_down[m.wParam & 255] = false;
    TranslateMessage(&m), DispatchMessageW(&m);
  }
  // Back to where they were.
  if (g.over && IsWindowVisible(g.over)) SetForegroundWindow(g.over);
  return 0;
}
