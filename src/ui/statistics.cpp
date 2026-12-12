#include "ui/statistics.h"
#include "animation/metrics.h"
#include "animation/scheduler.h"
#include "core/constants.h"
#include "core/status.h"
#include "localization/strings.h"
#include "model/query.h"
#include "model/state.h"
#include "settings/state.h"
#include "ui/gdi.h"
#include "ui/motion.h"
#include "ui/redraw.h"
#include "ui/state.h"
#include "ui/title_bar.h"

namespace attendance {
static thread_local PaintBuffer chartBuffer;

void PaintStatsChart(HWND hwnd, HDC hdc);
LRESULT CALLBACK ChartProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {
void UpdateChartScroll(HWND hwnd) {
  RECT client{};
  GetClientRect(hwnd, &client);
  auto layout = MeasureStatsChartLayout(hwnd, client.right);
  Ui().chartScrollY =
      std::clamp(Ui().chartScrollY, 0,
                 std::max(0, layout.contentHeight - (int)client.bottom));
  SCROLLINFO info{sizeof(info)};
  info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
  info.nMax = layout.contentHeight - 1;
  info.nPage = client.bottom;
  info.nPos = Ui().chartScrollY;
  SetScrollInfo(hwnd, SB_VERT, &info, TRUE);
  InvalidateRect(hwnd, nullptr, FALSE);
}
} // namespace

LRESULT CALLBACK ChartProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
  case WM_SIZE:
    UpdateChartScroll(hwnd);
    return 0;
  case WM_GETMINMAXINFO: {
    SIZE minimum = BoundedWindowSize(
        hwnd, 520, MeasureStatsChartLayout(hwnd, 520).contentHeight,
        WS_OVERLAPPEDWINDOW | WS_VSCROLL, 0);
    auto *info = reinterpret_cast<MINMAXINFO *>(lParam);
    info->ptMinTrackSize = {minimum.cx, minimum.cy};
    return 0;
  }
  case WM_MOUSEWHEEL:
    Ui().chartScrollY -=
        (int)std::lround(GET_WHEEL_DELTA_WPARAM(wParam) / 120.0 * 100);
    UpdateChartScroll(hwnd);
    return 0;
  case WM_VSCROLL: {
    SCROLLINFO info{sizeof(info)};
    info.fMask = SIF_ALL;
    GetScrollInfo(hwnd, SB_VERT, &info);
    switch (LOWORD(wParam)) {
    case SB_LINEUP:
      Ui().chartScrollY -= 40;
      break;
    case SB_LINEDOWN:
      Ui().chartScrollY += 40;
      break;
    case SB_PAGEUP:
      Ui().chartScrollY -= (int)info.nPage;
      break;
    case SB_PAGEDOWN:
      Ui().chartScrollY += (int)info.nPage;
      break;
    case SB_TOP:
      Ui().chartScrollY = 0;
      break;
    case SB_BOTTOM:
      Ui().chartScrollY = info.nMax;
      break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION:
      Ui().chartScrollY = info.nTrackPos;
      break;
    default:
      return 0;
    }
    UpdateChartScroll(hwnd);
    return 0;
  }
  case WM_KEYDOWN:
    if (wParam == VK_ESCAPE) {
      SendMessageW(hwnd, WM_CLOSE, 0, 0);
      return 0;
    }
    break;
  case WM_PAINT: {
    WorkSample paintSample;
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc{};
    GetClientRect(hwnd, &rc);
    auto buffer = chartBuffer.get(hdc, rc.right, rc.bottom);
    const auto &dirty = ps.rcPaint;
    int saved = buffer ? SaveDC(buffer) : 0;
    if (saved) {
      IntersectClipRect(buffer, dirty.left, dirty.top, dirty.right,
                        dirty.bottom);
      PaintStatsChart(hwnd, buffer);
      RestoreDC(buffer, saved);
    }
    if (!saved || !BitBlt(hdc, dirty.left, dirty.top, dirty.right - dirty.left,
                          dirty.bottom - dirty.top, buffer, dirty.left,
                          dirty.top, SRCCOPY))
      PaintStatsChart(hwnd, hdc);
    EndPaint(hwnd, &ps);
    return 0;
  }
  case WM_ERASEBKGND:
    return 1;
  case WM_APP_ANIMATION_TICK:
    AcknowledgeAnimationTick(hwnd);
    ApplyWindowOpacity(
        hwnd, (BYTE)std::lround(
                  255 * GetAnimationValue(hwnd, AnimChannel::Reveal, 1) *
                  (1 - GetAnimationValue(hwnd, AnimChannel::Close, 0))));
    InvalidateRect(hwnd, nullptr, FALSE);
    return 0;
  case WM_APP_ANIMATION_DONE:
    DestroyWindow(hwnd);
    return 0;
  case WM_CLOSE:
    BeginAnimatedClose(hwnd);
    return 0;
  case WM_DESTROY:
    chartBuffer.reset();
    RemoveAnimationState(hwnd);
    Ui().chartWindow = nullptr;
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void ShowStatsChart() {
  if (Ui().chartWindow && IsWindow(Ui().chartWindow)) {
    InvalidateRect(Ui().chartWindow, nullptr, FALSE);
    SetForegroundWindow(Ui().chartWindow);
    return;
  }

  HINSTANCE instance = GetModuleHandleW(nullptr);
  const wchar_t *className = L"AttendanceStatsChart";
  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = ChartProc;
    wc.hInstance = instance;
    wc.lpszClassName = className;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    RegisterClassW(&wc);
    registered = true;
  }
  std::wstring chartTitle =
      Tr(L"Statistics Chart", L"\u7edf\u8ba1\u56fe\u8868");
  Ui().chartScrollY = 0;
  SIZE size = BoundedWindowSize(
      Ui().hwnd, 800, MeasureStatsChartLayout(Ui().hwnd, 800).contentHeight,
      WS_OVERLAPPEDWINDOW | WS_VSCROLL, 0);
  Ui().chartWindow = CreateWindowExW(
      0, className, chartTitle.c_str(),
      WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VSCROLL, CW_USEDEFAULT,
      CW_USEDEFAULT, size.cx, size.cy, Ui().hwnd, nullptr, instance, nullptr);
  ApplyWindowAppearance(Ui().chartWindow);
  CenterOwnedWindow(Ui().chartWindow, Ui().hwnd);
  StartWindowReveal(Ui().chartWindow, 190);
  ApplyWindowOpacity(Ui().chartWindow,
                     Settings().animationLevel == AnimationLevel::Off ? 255
                                                                      : 0);
  ShowWindow(Ui().chartWindow, SW_SHOW);
  UpdateWindow(Ui().chartWindow);
}

} // namespace attendance
