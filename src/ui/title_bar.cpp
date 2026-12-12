#include "ui/title_bar.h"
#include "core/constants.h"
#include "ui/state.h"
#include "ui/theme.h"

namespace attendance {

TitleBarVisualState CurrentTitleBarVisualState();
void ApplyTitleBarThemeAttributes(HWND hwnd);
TitleBarVisualState CurrentTitleBarVisualState() {
  TitleBarVisualState state;
  state.caption = Ui().COLOR_PANEL;
  state.border = Ui().COLOR_BORDER;
  state.dark = IsRenderedPaletteDark();
  state.text = state.dark ? RGB(255, 255, 255) : RGB(0, 0, 0);
  return state;
}

void ApplyTitleBarThemeAttributes(HWND hwnd) {
  if (!hwnd || !IsWindow(hwnd))
    return;
  TitleBarVisualState state = CurrentTitleBarVisualState();
  BOOL dark = state.dark ? TRUE : FALSE;
  DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark,
                        sizeof(dark));
  DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &state.caption,
                        sizeof(state.caption));
  DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &state.text,
                        sizeof(state.text));
  DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &state.border,
                        sizeof(state.border));
}

void ApplyWindowAppearance(HWND hwnd) {
  if (!hwnd || !IsWindow(hwnd))
    return;
  // Probe support without relying on version shims or changing a system
  // setting.
  int corner = 0;
  if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE,
                                   &corner, sizeof(corner))))
    return;
  // The value of DWMSBT_NONE is stable even with pre-22621 SDKs.
  // Older DWM versions reject this attribute. Never substitute blur.
  constexpr int noBackdrop = 1;
  constexpr int roundCorners = 2;
  DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &noBackdrop,
                        sizeof(noBackdrop));
  DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &roundCorners,
                        sizeof(roundCorners));
  ApplyTitleBarThemeAttributes(hwnd);
}

void RefreshOpenAppTitleBars() {
  for (HWND window : {Ui().hwnd, Ui().settingsWindow, Ui().quickRollCallWindow,
                      Ui().chartWindow})
    ApplyWindowAppearance(window);
}

void ApplyWindowOpacity(HWND window, BYTE alpha) {
  auto style = GetWindowLongPtrW(window, GWL_EXSTYLE);
  if (alpha == 255) {
    if (style & WS_EX_LAYERED) {
      SetWindowLongPtrW(window, GWL_EXSTYLE, style & ~WS_EX_LAYERED);
      RedrawWindow(window, nullptr, nullptr,
                   RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN | RDW_NOERASE);
    }
    return;
  }
  if (!(style & WS_EX_LAYERED))
    SetWindowLongPtrW(window, GWL_EXSTYLE, style | WS_EX_LAYERED);
  BYTE previous = 255;
  DWORD flags = 0;
  COLORREF key = 0;
  if (!GetLayeredWindowAttributes(window, &key, &previous, &flags) ||
      previous != alpha)
    SetLayeredWindowAttributes(window, 0, alpha, LWA_ALPHA);
}

void CenterOwnedWindow(HWND window, HWND owner) {
  if (!window)
    return;
  RECT windowRc{};
  if (!GetWindowRect(window, &windowRc))
    return;

  HMONITOR monitor = MonitorFromWindow(
      owner && IsWindow(owner) ? owner : window, MONITOR_DEFAULTTONEAREST);
  MONITORINFO mi{};
  mi.cbSize = sizeof(mi);
  if (!GetMonitorInfoW(monitor, &mi))
    return;

  RECT anchor = mi.rcWork;
  if (owner && IsWindow(owner))
    GetWindowRect(owner, &anchor);
  int width = windowRc.right - windowRc.left;
  int height = windowRc.bottom - windowRc.top;
  int x = anchor.left + ((anchor.right - anchor.left) - width) / 2;
  int y = anchor.top + ((anchor.bottom - anchor.top) - height) / 2;
  x = std::clamp(x, (int)mi.rcWork.left,
                 std::max((int)mi.rcWork.left, (int)mi.rcWork.right - width));
  y = std::clamp(y, (int)mi.rcWork.top,
                 std::max((int)mi.rcWork.top, (int)mi.rcWork.bottom - height));
  SetWindowPos(window, nullptr, x, y, 0, 0,
               SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

} // namespace attendance
