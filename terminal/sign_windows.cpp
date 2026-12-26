#include "sign.hpp"

#include <zengine/assets.hpp>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <mutex>
#include <thread>
#include <utility>

namespace terminal {

namespace {
constexpr UINT it_was_picked = WM_APP + 1;
constexpr const wchar_t* class_name = L"WeaverOS sign";
} // namespace

/// Its thread has it as well, and may have it longer: it is not waited for where it stands still.
struct Sign::Impl {
  std::function<void()> picked;
  std::function<bool()> before;
  const HANDLE news = ::CreateEventW(nullptr, FALSE, FALSE, nullptr);
  std::mutex m; // the two rows below: how it is to be
  std::wstring words;
  bool there = false, anew = false, over = false, told = false; ///< the last: there is something new in them
  HWND window = nullptr; ///< the thread's own

  ~Impl() {
    if (news) ::CloseHandle(news);
  }

  static LRESULT CALLBACK hear(HWND w, UINT m, WPARAM a, LPARAM b) {
    auto* const self = reinterpret_cast<Impl*>(::GetWindowLongPtrW(w, GWLP_USERDATA));
    if (self) switch (m) {
      case WM_QUERYOPEN: return ::PostMessageW(w, it_was_picked, 0, 0), FALSE; // it stays as it is, whoever wants it open
      case it_was_picked: return self->picked(), 0; // it has the front, and hands it on: were it hidden first, Windows would give that to somebody else
      case WM_CLOSE: return ::ShowWindow(w, SW_HIDE), 0; // by the cross on its small picture: until there is something new
      default: break;
    }
    return ::DefWindowProcW(w, m, a, b);
  }

  void work() {
    WNDCLASSW c{};
    c.lpfnWndProc = hear, c.hInstance = ::GetModuleHandleW(nullptr), c.lpszClassName = class_name, c.hIcon = ::LoadIconW(c.hInstance, MAKEINTRESOURCEW(1));
    ::RegisterClassW(&c);
    if (before && !before()) return;
    // Minimized from the first, and before anybody calls: this is what may take long, and not the showing.
    window = ::CreateWindowExW(WS_EX_APPWINDOW, class_name, L"", WS_OVERLAPPED | WS_SYSMENU | WS_MINIMIZEBOX | WS_MINIMIZE, 0, 0, 200, 100, nullptr, nullptr, c.hInstance, nullptr);
    if (!window) return;
    ::SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    while (is_as_wanted()) {
      (void)::MsgWaitForMultipleObjectsEx(1, &news, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
      for (MSG each; ::PeekMessageW(&each, nullptr, 0, 0, PM_REMOVE);) ::DispatchMessageW(&each);
    }
    ::DestroyWindow(window);
  }
  /// Whether there is to be one at all, still.
  bool is_as_wanted() {
    std::wstring says;
    bool stands = false, fresh = false;
    {
      const std::lock_guard lock(m);
      if (over) return false;
      if (!told) return true;
      told = false, says = words, stands = there, fresh = std::exchange(anew, false);
    }
    const bool stood = ::IsWindowVisible(window);
    if (!stands) return stood ? ::ShowWindow(window, SW_HIDE) : FALSE, true;
    ::SetWindowTextW(window, says.c_str());
    if (!stood) ::ShowWindow(window, SW_SHOWNA);
    FLASHWINFO how{sizeof how, window, FLASHW_TRAY, fresh ? 3u : 1u, 0}; // and stays lit after them
    if (fresh || !stood) ::FlashWindowEx(&how);
    return true;
  }
};

Sign::Sign(std::function<void()> picked, std::function<bool()> before) : _(std::make_shared<Impl>()) {
  _->picked = std::move(picked), _->before = std::move(before);
  if (_->news) std::thread([its = _] { its->work(); }).detach();
}
Sign::~Sign() {
  const std::lock_guard lock(_->m);
  _->over = true, (void)::SetEvent(_->news);
}
void Sign::stands(const std::string& words, bool anew) {
  const std::lock_guard lock(_->m);
  _->words = zen::detail::path_of(words + "  \xc2\xb7  WeaverOS").wstring(), _->there = true, _->anew = _->anew || anew, _->told = true;
  (void)::SetEvent(_->news);
}
void Sign::goes() {
  const std::lock_guard lock(_->m);
  if (!std::exchange(_->there, false)) return;
  _->anew = false, _->told = true, (void)::SetEvent(_->news);
}

} // namespace terminal
