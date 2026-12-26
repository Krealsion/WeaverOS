#include "sign.hpp"

#include <zengine/assets.hpp>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <utility>

namespace terminal {

namespace {
constexpr UINT it_was_picked = WM_APP + 1;
constexpr const wchar_t* class_name = L"WeaverOS sign";
} // namespace

struct Sign::Impl {
  std::function<void()> picked;
  HWND window = nullptr;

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
};

Sign::Sign(std::function<void()> picked) : _(std::make_unique<Impl>()) {
  _->picked = std::move(picked);
  WNDCLASSW c{};
  c.lpfnWndProc = Impl::hear, c.hInstance = ::GetModuleHandleW(nullptr), c.lpszClassName = class_name, c.hIcon = ::LoadIconW(c.hInstance, MAKEINTRESOURCEW(1));
  ::RegisterClassW(&c);
  _->window = ::CreateWindowExW(WS_EX_APPWINDOW, class_name, L"", WS_OVERLAPPED | WS_SYSMENU | WS_MINIMIZEBOX, 0, 0, 200, 100, nullptr, nullptr, c.hInstance, nullptr);
  if (_->window) ::SetWindowLongPtrW(_->window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(_.get()));
}
Sign::~Sign() {
  if (_->window) ::DestroyWindow(_->window);
}
void Sign::stands(const std::string& words, bool anew) {
  if (!_->window) return;
  ::SetWindowTextW(_->window, zen::detail::path_of(words + "  \xc2\xb7  WeaverOS").c_str());
  const bool there = ::IsWindowVisible(_->window);
  if (!there) ::ShowWindow(_->window, SW_SHOWMINNOACTIVE);
  FLASHWINFO how{sizeof how, _->window, FLASHW_TRAY, anew ? 3u : 1u, 0}; // and stays lit after them
  if (anew || !there) ::FlashWindowEx(&how);
}
void Sign::goes() {
  if (_->window && ::IsWindowVisible(_->window)) ::ShowWindow(_->window, SW_HIDE);
}

} // namespace terminal
