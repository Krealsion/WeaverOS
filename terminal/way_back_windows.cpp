#include "way_back.hpp"

#include <zengine/assets.hpp>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <dwmapi.h>
#include <shellscalingapi.h>

#include <algorithm>
#include <utility>

namespace terminal {

namespace {
constexpr const wchar_t* class_name = L"WeaverOS way back";
COLORREF in_windows(const zen::Color& c) { return RGB(c.red, c.green, c.blue); }
} // namespace

struct WayBack::Impl {
  std::function<void()> picked;
  HWND window = nullptr;
  std::wstring words;
  COLORREF ground = 0, text = 0;
  HFONT font = nullptr;

  static LRESULT CALLBACK hear(HWND w, UINT m, WPARAM a, LPARAM b) {
    auto* const self = reinterpret_cast<Impl*>(::GetWindowLongPtrW(w, GWLP_USERDATA));
    if (self) switch (m) {
      case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
      case WM_LBUTTONUP: return self->picked(), 0;
      case WM_SETCURSOR: return ::SetCursor(::LoadCursorW(nullptr, MAKEINTRESOURCEW(32649))), TRUE; // IDC_HAND, which has no wide name here
      case WM_PAINT: return self->draw(), 0;
      default: break;
    }
    return ::DefWindowProcW(w, m, a, b);
  }
  void draw() const {
    PAINTSTRUCT p{};
    const HDC on = ::BeginPaint(window, &p);
    RECT r{};
    ::GetClientRect(window, &r);
    const HBRUSH fill = ::CreateSolidBrush(ground);
    ::FillRect(on, &r, fill), ::DeleteObject(fill);
    const HGDIOBJ was = ::SelectObject(on, font);
    ::SetBkMode(on, TRANSPARENT), ::SetTextColor(on, text);
    ::DrawTextW(on, words.c_str(), -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ::SelectObject(on, was);
    ::EndPaint(window, &p);
  }
};

WayBack::WayBack(std::function<void()> picked) : _(std::make_unique<Impl>()) {
  _->picked = std::move(picked);
  WNDCLASSW c{};
  c.lpfnWndProc = Impl::hear, c.hInstance = ::GetModuleHandleW(nullptr), c.lpszClassName = class_name;
  ::RegisterClassW(&c);
  _->window = ::CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, class_name, L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, c.hInstance, nullptr);
  if (_->window) ::SetWindowLongPtrW(_->window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(_.get()));
}
WayBack::~WayBack() {
  if (_->window) ::DestroyWindow(_->window);
  if (_->font) ::DeleteObject(_->font);
}

void WayBack::stands(const std::string& words, zen::Vector2 on, const zen::Color& ground, const zen::Color& text, const zen::Color& rim) {
  if (!_->window) return;
  const HMONITOR which = ::MonitorFromPoint({LONG(on.x), LONG(on.y)}, MONITOR_DEFAULTTOPRIMARY);
  MONITORINFO screen{sizeof screen};
  ::GetMonitorInfoW(which, &screen);
  UINT dpi = 96, also = 96;
  if (FAILED(::GetDpiForMonitor(which, MDT_EFFECTIVE_DPI, &dpi, &also))) dpi = 96;
  if (_->font) ::DeleteObject(_->font);
  _->font = ::CreateFontW(-::MulDiv(17, int(dpi), 96), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, VARIABLE_PITCH, L"Segoe UI");
  _->words = zen::detail::path_of(words).wstring(), _->ground = in_windows(ground), _->text = in_windows(text);
  SIZE wide{};
  const HDC dc = ::GetDC(_->window);
  const HGDIOBJ was = ::SelectObject(dc, _->font);
  ::GetTextExtentPoint32W(dc, _->words.c_str(), int(_->words.size()), &wide);
  ::SelectObject(dc, was), ::ReleaseDC(_->window, dc);
  const RECT& r = screen.rcWork; // over the taskbar and not under it
  const int w = std::min<int>(wide.cx + ::MulDiv(56, int(dpi), 96), r.right - r.left), h = wide.cy + ::MulDiv(24, int(dpi), 96);
  const DWM_WINDOW_CORNER_PREFERENCE round = DWMWCP_ROUND;
  const COLORREF edge = in_windows(rim);
  (void)::DwmSetWindowAttribute(_->window, DWMWA_WINDOW_CORNER_PREFERENCE, &round, sizeof round);
  (void)::DwmSetWindowAttribute(_->window, DWMWA_BORDER_COLOR, &edge, sizeof edge);
  ::SetWindowPos(_->window, HWND_TOPMOST, r.left + (r.right - r.left - w) / 2, r.bottom - h - ::MulDiv(40, int(dpi), 96), w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
  ::InvalidateRect(_->window, nullptr, FALSE);
}
void WayBack::goes() {
  if (_->window && ::IsWindowVisible(_->window)) ::ShowWindow(_->window, SW_HIDE);
}

} // namespace terminal
