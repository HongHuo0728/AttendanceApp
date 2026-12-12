#include "animation/metrics.h"
#include "ui/popup_internal.h"
#include "ui/popup_menu.h"
#include "animation/scheduler.h"
#include "core/constants.h"
#include "settings/state.h"
#include "ui/drawing.h"
#include "ui/layout.h"
#include "ui/motion.h"
#include "ui/state.h"
#include "ui/title_bar.h"

namespace attendance {


void ApplyThemedMenuReveal(HWND hwnd, ThemedMenuState *state) {
  if (!hwnd || !state)
    return;
  double reveal = GetAnimationValue(hwnd, AnimChannel::Reveal, 1) *
                  (1 - GetAnimationValue(hwnd, AnimChannel::Close, 0));
  ClipPaperWindow(hwnd, reveal,
                  GetPropW(hwnd, L"Attendance.PopupUp") != nullptr);
  InvalidateRect(hwnd, nullptr, FALSE);
}

void CloseThemedPopupMenu(HWND hwnd, ThemedMenuState *state, int selected) {
  if (!state || state->closing)
    return;
  state->selected = selected;
  state->closing = true;
  if (state->comboAnchor && IsWindow(state->comboAnchor))
    StartAnimation(state->comboAnchor, AnimChannel::ComboOpen, 0,
                   Visual::CloseMs);
  if (GetCapture() == hwnd) ReleaseCapture();
  BeginAnimatedClose(hwnd, Visual::CloseMs);
}

LRESULT CALLBACK ThemedMenuProc(HWND hwnd, UINT msg, WPARAM wParam,
                                LPARAM lParam) {
  auto *state = reinterpret_cast<ThemedMenuState *>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
  case WM_NCCREATE: {
    auto *create = reinterpret_cast<CREATESTRUCTW *>(lParam);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                      reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    return TRUE;
  }
  case WM_PAINT: {
    WorkSample paintSample;
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd, &ps);
    if (state)
      PaintThemedPopupMenu(hwnd, hdc, state);
    EndPaint(hwnd, &ps);
    return 0;
  }
  case WM_ERASEBKGND:
    return 1;
  case WM_SIZE:
    ReleaseThemedMenuBuffer(state);
    InvalidateRect(hwnd, nullptr, FALSE);
    return 0;
  case WM_MOUSEMOVE:
    if (state && !state->closing) {
      POINT mouse{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
      auto drag = (INT_PTR)GetPropW(hwnd, L"Attendance.MenuScrollDrag");
      if (drag) {
        RECT thumb = ThemedMenuScrollThumb(state);
        int travel =
            std::max(1, state->height - 16 - (int)(thumb.bottom - thumb.top));
        double fraction =
            std::clamp((mouse.y - 8 - (drag - 1)) / (double)travel, 0.0, 1.0);
        int next = (int)std::lround(fraction * state->maxScrollY);
        ScrollThemedMenu(hwnd, state, next - state->scrollY);
        return 0;
      }
      bool actuallyMoved = !state->hasMousePoint ||
                           mouse.x != state->lastMouse.x ||
                           mouse.y != state->lastMouse.y;
      state->lastMouse = mouse;
      state->hasMousePoint = true;
      if (state->keyboardMode && !actuallyMoved)
        return 0;
      state->keyboardMode = false;
      RECT viewport =
          PaperViewport(state->width, state->height,
                        GetAnimationValue(hwnd, AnimChannel::Reveal, 1),
                        GetPropW(hwnd, L"Attendance.PopupUp") != nullptr);
      int next = PtInRect(&viewport, mouse) &&
                         (!state->scrollable || mouse.x < state->width - 16)
                     ? ThemedMenuHitTest(state, mouse.y)
                     : -1;
      if (next != state->hover) {
        RECT oldRc = ThemedMenuItemRect(hwnd, state, state->hover);
        state->hover = next;
        StartAnimation(hwnd, AnimChannel::Hover, next >= 0 ? 1.0 : 0.0, 110);
        RECT newRc = ThemedMenuItemRect(hwnd, state, state->hover);
        InvalidateRect(hwnd, &oldRc, FALSE);
        InvalidateRect(hwnd, &newRc, FALSE);
      }
    }
    return 0;
  case WM_MOUSEWHEEL:
    if (state && !state->closing && state->scrollable) {
      state->keyboardMode = false;
      state->hover = -1;
      QueueThemedMenuSmoothScroll(hwnd, state, GET_WHEEL_DELTA_WPARAM(wParam));
      return 0;
    }
    break;
  case WM_LBUTTONDOWN:
    if (state && !state->closing) {
      SetPropW(hwnd, L"Attendance.MenuPressed", (HANDLE)1);
      state->smoothScrollStartY = state->scrollY;
      state->smoothScrollCurrentY = state->scrollY;
      state->smoothScrollTargetY = state->scrollY;
      state->smoothScrollStartMs = 0;
      POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
      RECT rc{};
      GetClientRect(hwnd, &rc);
      if (!PtInRect(&rc, pt)) {
        CloseThemedPopupMenu(hwnd, state, 0);
        return 0;
      }
      if (state->scrollable && pt.x >= rc.right - 16) {
        SetPropW(hwnd, L"Attendance.MenuScrollPressed", (HANDLE)1);
        state->keyboardMode = false;
        state->hover = -1;
        RECT thumb = ThemedMenuScrollThumb(state);
        if (pt.y >= thumb.top && pt.y < thumb.bottom)
          SetPropW(hwnd, L"Attendance.MenuScrollDrag",
                   (HANDLE)(INT_PTR)(pt.y - thumb.top + 1));
        else
          ScrollThemedMenu(hwnd, state,
                           pt.y < thumb.top ? -state->height : state->height);
        return 0;
      }
    }
    return 0;
  case WM_LBUTTONUP:
    if (state && !state->closing) {
      if (RemovePropW(hwnd, L"Attendance.MenuScrollPressed")) {
        RemovePropW(hwnd, L"Attendance.MenuScrollDrag");
        RemovePropW(hwnd, L"Attendance.MenuPressed");
        return 0;
      }
      if (!RemovePropW(hwnd, L"Attendance.MenuPressed"))
        return 0;
      POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
      if (state->scrollable && point.x >= state->width - 16)
        return 0;
      RECT viewport =
          PaperViewport(state->width, state->height,
                        GetAnimationValue(hwnd, AnimChannel::Reveal, 1),
                        GetPropW(hwnd, L"Attendance.PopupUp") != nullptr);
      int hit =
          PtInRect(&viewport, point) ? ThemedMenuHitTest(state, point.y) : -1;
      CloseThemedPopupMenu(hwnd, state,
                           hit >= 0 ? state->items[hit].command : 0);
    }
    return 0;
  case WM_KEYDOWN:
    if (wParam == VK_ESCAPE && state && !state->closing) {
      CloseThemedPopupMenu(hwnd, state, 0);
      return 0;
    }
    if (state && !state->closing) {
      if (state->comboAnchor && (wParam == VK_F4 || wParam == VK_TAB)) {
        CloseThemedPopupMenu(hwnd, state, 0);
        if (wParam == VK_TAB) {
          HWND owner = GetAncestor(state->comboAnchor, GA_ROOT);
          HWND next = GetNextDlgTabItem(owner, state->comboAnchor,
                                        (GetKeyState(VK_SHIFT) & 0x8000) != 0);
          if (next) {
            SetPropW(state->comboAnchor, L"Attendance.ComboFocusMoved",
                     (HANDLE)1);
            SetFocus(next);
          }
        }
        return 0;
      }
      if (wParam == VK_RETURN || (wParam == VK_SPACE && !state->comboAnchor)) {
        if (state->hover >= 0 && state->hover < (int)state->items.size() &&
            !state->items[state->hover].separator) {
          CloseThemedPopupMenu(hwnd, state, state->items[state->hover].command);
        }
        return 0;
      }
      if (wParam == VK_HOME) {
        SelectThemedMenuItem(hwnd, state, FirstThemedMenuItem(state));
        return 0;
      }
      if (wParam == VK_END) {
        SelectThemedMenuItem(hwnd, state, LastThemedMenuItem(state));
        return 0;
      }
      if (wParam == VK_UP || wParam == VK_DOWN || wParam == VK_PRIOR ||
          wParam == VK_NEXT) {
        int direction = (wParam == VK_UP || wParam == VK_PRIOR) ? -1 : 1;
        int steps = (wParam == VK_PRIOR || wParam == VK_NEXT) ? 6 : 1;
        int index = state->hover;
        if (index < 0) {
          index = direction > 0 ? FirstThemedMenuItem(state)
                                : LastThemedMenuItem(state);
        } else {
          for (int i = 0; i < steps; ++i) {
            int next = FindThemedMenuItem(state, index, direction);
            if (next < 0)
              break;
            index = next;
          }
        }
        SelectThemedMenuItem(hwnd, state, index);
        return 0;
      }
    }
    break;
  case WM_SYSKEYDOWN:
    if (state && state->comboAnchor &&
        (wParam == VK_UP || wParam == VK_DOWN || wParam == VK_F4)) {
      CloseThemedPopupMenu(hwnd, state, 0);
      return 0;
    }
    break;
  case WM_CHAR:
    if (state && state->comboAnchor && !state->closing && wParam >= 32) {
      int match = UpdateThemedMenuTypeAhead(*state, (wchar_t)wParam, AnimationNowMs());
      if (match >= 0) SelectThemedMenuItem(hwnd, state, match);
      return 0;
    }
    break;
  case WM_CANCELMODE:
    CloseThemedPopupMenu(hwnd, state, 0);
    return 0;
  case WM_ACTIVATE:
    if (LOWORD(wParam) == WA_INACTIVE && state && !state->done &&
        !state->closing) {
      CloseThemedPopupMenu(hwnd, state, 0);
      return 0;
    }
    break;
  case WM_CAPTURECHANGED:
    if (state && !state->done && !state->closing && (HWND)lParam != hwnd) {
      CloseThemedPopupMenu(hwnd, state, 0);
      return 0;
    }
    break;
  case WM_APP_ANIMATION_TICK:
    AcknowledgeAnimationTick(hwnd);
    if (state) {
      if (!state->closing)
        UpdateThemedMenuSmoothScroll(hwnd, state);
      ApplyThemedMenuReveal(hwnd, state);
    }
    return 0;
  case WM_APP_ANIMATION_DONE:
    DestroyWindow(hwnd);
    return 0;
  case WM_DESTROY:
    if (GetCapture() == hwnd) ReleaseCapture();
    if (state) {
      ReleaseThemedMenuBuffer(state);
      state->done = true;
    }
    RemoveAnimationState(hwnd);
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void RegisterThemedMenuClass() {
  static bool registered = false;
  if (registered)
    return;

  WNDCLASSW wc{};
  wc.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW;
  wc.lpfnWndProc = ThemedMenuProc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.lpszClassName = L"AttendanceThemedPopupMenu";
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = nullptr;
  RegisterClassW(&wc);
  registered = true;
}

int MeasureThemedMenuWidth(const std::vector<ThemedMenuItem> &items) {
  HDC hdc = GetDC(Ui().hwnd);
  HGDIOBJ oldFont = SelectObject(hdc, Ui().font);
  int width = 180;
  for (const auto &item : items) {
    if (item.separator)
      continue;
    SIZE size{};
    GetTextExtentPoint32W(hdc, item.text.c_str(), (int)item.text.size(), &size);
    width = std::max(width, (int)size.cx + 42);
  }
  SelectObject(hdc, oldFont);
  ReleaseDC(Ui().hwnd, hdc);
  return width;
}

int ShowThemedPopupMenu(HWND button, const std::vector<ThemedMenuItem> &items,
                        const ThemedMenuOptions &options) {
  if (!button || items.empty())
    return 0;
  ThemedMenuState state;
  state.items = items;
  state.comboAnchor = options.comboChoice ? button : nullptr;
  state.checkedIndex = options.selectedIndex;
  state.hover = options.selectedIndex;
  state.keyboardMode = options.selectedIndex >= 0;
  state.mainScrollX = Ui().scrollX;
  state.mainScrollY = Ui().scrollY;
  ++Ui().openThemedPopupMenus;
  RegisterThemedMenuClass();

  RECT buttonRc{};
  GetWindowRect(button, &buttonRc);
  MONITORINFO mi{sizeof(mi)};
  bool haveWorkArea = GetMonitorInfoW(
      MonitorFromRect(&buttonRc, MONITOR_DEFAULTTONEAREST), &mi) != FALSE;
  int width = MeasureThemedMenuWidth(items);
  if (options.comboChoice)
    width = std::max(width + 20, (int)(buttonRc.right - buttonRc.left));
  if (haveWorkArea)
    width = std::min(width, std::max(1, (int)(mi.rcWork.right - mi.rcWork.left) - 8));
  HDC measureDc = GetDC(button);
  HGDIOBJ oldFont = SelectObject(measureDc, Ui().font);
  for (const auto &item : items) {
    // Reserve the checkmark, both margins and the scrollbar before measuring.
    RECT text{0, 0, std::max(1, width - (options.comboChoice ? 76 : 56)), 0};
    DrawTextW(measureDc, item.text.c_str(), -1, &text,
              DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    state.itemHeights.push_back(
        std::max(Settings().layoutDensity == LayoutDensity::Compact ? 36 : 40,
                 (int)text.bottom + 16));
  }
  SelectObject(measureDc, oldFont);
  ReleaseDC(button, measureDc);
  int rowTop = THEMED_MENU_PAD_Y;
  for (int index = 0; index < (int)items.size(); ++index) {
    state.itemTops.push_back(rowTop);
    rowTop += MenuRowHeight(&state, index);
  }
  state.contentHeight = ThemedMenuTotalHeight(&state);
  int height = state.contentHeight;
  int x = buttonRc.right - width;
  if (options.comboChoice)
    x = buttonRc.left;
  int y = buttonRc.bottom + 4;

  if (haveWorkArea) {
    int workHeight = (int)(mi.rcWork.bottom - mi.rcWork.top);
    int maxHeight = std::max(1, std::min(THEMED_MENU_MAX_H, workHeight - 8));
    if (height > maxHeight) {
      state.scrollable = true;
      height = maxHeight;
      state.maxScrollY = std::max(0, state.contentHeight - height);
    }
    int minX = (int)mi.rcWork.left + 4;
    int maxX = std::max(minX, (int)mi.rcWork.right - width - 4);
    int minY = (int)mi.rcWork.top + 4;
    int maxY = std::max(minY, (int)mi.rcWork.bottom - height - 4);
    x = std::clamp(x, minX, maxX);
    if (y + height > (int)mi.rcWork.bottom)
      y = (int)buttonRc.top - height - 4;
    y = std::clamp(y, minY, maxY);
  }
  state.finalX = x;
  state.finalY = y;
  state.width = width;
  state.height = height;

  HWND popup =
      CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
                      L"AttendanceThemedPopupMenu", L"", WS_POPUP, state.finalX,
                      state.finalY, width, height, GetAncestor(button, GA_ROOT),
                      nullptr, GetModuleHandleW(nullptr), &state);
  if (!popup) {
    --Ui().openThemedPopupMenus;
    return 0;
  }

  ApplyWindowAppearance(popup);
  if (y < buttonRc.top)
    SetPropW(popup, L"Attendance.PopupUp", (HANDLE)1);
  StartWindowReveal(popup, Visual::OpenMs);
  if (options.comboChoice) {
    SetPropW(button, L"Attendance.ComboPopup", popup);
    EnsureThemedMenuItemVisible(popup, &state, options.selectedIndex);
  }
  ShowWindow(popup, SW_SHOWNOACTIVATE);
  ApplyThemedMenuReveal(popup, &state);
  SetCapture(popup);
  SetFocus(popup);

  MSG msg{};
  while (!state.done && IsWindow(popup)) {
    int messageResult = GetMessageW(&msg, nullptr, 0, 0);
    if (messageResult == 0) {
      PostQuitMessage((int)msg.wParam);
      break;
    }
    if (messageResult == -1)
      break;
    ObserveMessage(msg);
    if ((msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN ||
         msg.message == WM_MOUSEWHEEL || msg.message == WM_CHAR) &&
        msg.hwnd != popup) {
      if (state.comboAnchor && msg.message == WM_KEYDOWN &&
          msg.wParam != VK_RETURN)
        TranslateMessage(&msg);
      SendMessageW(popup, msg.message, msg.wParam, msg.lParam);
      continue;
    }
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  --Ui().openThemedPopupMenus;
  if (IsWindow(popup))
    DestroyWindow(popup);
  if (options.comboChoice && IsWindow(button)) {
    RemovePropW(button, L"Attendance.ComboPopup");
    StartAnimation(button, AnimChannel::ComboOpen, 0, Visual::CloseMs);
  }
  if (!options.comboChoice && IsWindow(button) &&
      GetActiveWindow() == GetAncestor(button, GA_ROOT)) SetFocus(button);
  InvalidateRect(button, nullptr, FALSE);
  if (Ui().scrollX != state.mainScrollX || Ui().scrollY != state.mainScrollY) {
    Ui().scrollX = state.mainScrollX;
    Ui().scrollY = state.mainScrollY;
    ResizeLayout(Ui().hwnd);
    InvalidateRect(Ui().hwnd, nullptr, FALSE);
  }
  return state.selected;
}

} // namespace attendance
