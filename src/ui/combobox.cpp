#include "animation/metrics.h"
#include "ui/combobox.h"
#include "animation/scheduler.h"
#include "core/constants.h"
#include "settings/fonts.h"
#include "settings/state.h"
#include "ui/controls.h"
#include "ui/drawing.h"
#include "ui/motion.h"
#include "ui/popup_menu.h"
#include "ui/redraw.h"
#include "ui/settings_window.h"
#include "ui/state.h"
#include "ui/theme.h"

namespace attendance {

void NotifyComboSelection(HWND combo, int index);
void ShowThemedComboPopup(HWND combo);
LRESULT CALLBACK ComboPaintProc(HWND hwnd, UINT msg, WPARAM wParam,
                                LPARAM lParam, UINT_PTR, DWORD_PTR);

std::wstring GetComboSelectedText(HWND combo) {
  int index = (int)SendMessageW(combo, CB_GETCURSEL, 0, 0);
  if (index < 0)
    return {};
  int len = (int)SendMessageW(combo, CB_GETLBTEXTLEN, index, 0);
  if (len < 0)
    return {};
  std::wstring text(len + 1, L'\0');
  SendMessageW(combo, CB_GETLBTEXT, index, (LPARAM)text.data());
  text.resize(len);
  return text;
}

void CommitComboSelectionNow(HWND combo) {
  if (!combo)
    return;
  InvalidateRect(combo, nullptr, FALSE);
  COMBOBOXINFO info{};
  info.cbSize = sizeof(info);
  if (GetComboBoxInfo(combo, &info) && info.hwndList) {
    InvalidateRect(info.hwndList, nullptr, FALSE);
  }
}

void NotifyComboSelection(HWND combo, int index) {
  if (!combo || index < 0 || index >= SendMessageW(combo, CB_GETCOUNT, 0, 0))
    return;
  if ((int)SendMessageW(combo, CB_GETCURSEL, 0, 0) != index) {
    SendMessageW(combo, CB_SETCURSEL, index, 0);
    HWND parent = GetParent(combo);
    if (parent) {
      SendMessageW(parent, WM_COMMAND,
                   MAKEWPARAM(GetDlgCtrlID(combo), CBN_SELCHANGE),
                   (LPARAM)combo);
    }
  }
  InvalidateRect(combo, nullptr, FALSE);
}

void StopSmoothScrollingNow() {
  CancelAnimationChannel(AnimChannel::SmoothScroll);
}

LRESULT CALLBACK ComboPaintProc(HWND hwnd, UINT msg, WPARAM wParam,
                                LPARAM lParam, UINT_PTR, DWORD_PTR) {
  bool themed = (GetWindowLongPtrW(hwnd, GWL_STYLE) & 3) == CBS_DROPDOWNLIST;
  switch (msg) {
  case CB_GETDROPPEDSTATE:
    if (themed)
      return GetPropW(hwnd, L"Attendance.ComboPopupOpen") != nullptr;
    break;
  case CB_SHOWDROPDOWN:
    if (themed) {
      if (wParam)
        ShowThemedComboPopup(hwnd);
      else if (HWND popup = (HWND)GetPropW(hwnd, L"Attendance.ComboPopup"))
        SendMessageW(popup, WM_CANCELMODE, 0, 0);
      return 0;
    }
    break;
  case WM_LBUTTONDOWN:
  case WM_LBUTTONDBLCLK:
    if (themed) {
      ShowThemedComboPopup(hwnd);
      return 0;
    }
    break;
  case WM_KEYDOWN:
  case WM_SYSKEYDOWN:
    if (themed && (wParam == VK_F4 || wParam == VK_SPACE ||
                   ((GetKeyState(VK_MENU) & 0x8000) &&
                    (wParam == VK_DOWN || wParam == VK_UP)))) {
      ShowThemedComboPopup(hwnd);
      return 0;
    }
    break;
  case WM_CHAR:
    if (themed && (wParam == VK_SPACE || wParam == VK_RETURN))
      return 0;
    break;
  case WM_MOUSEWHEEL:
    if (IsSettingsControl(hwnd) &&
        !SendMessageW(hwnd, CB_GETDROPPEDSTATE, 0, 0))
      return SendMessageW(Ui().settingsWindow, msg, wParam, lParam);
    break;
  case WM_APP_COMMIT_COMBO_SELECTION:
    SendMessageW(hwnd, CB_SHOWDROPDOWN, FALSE, 0);
    NotifyComboSelection(hwnd, static_cast<int>(wParam));
    return 0;
  case WM_NCDESTROY:
    RemoveWindowSubclass(hwnd, ComboPaintProc, 5);
    return DefSubclassProc(hwnd, msg, wParam, lParam);
  case WM_PAINT: {
    WorkSample paintSample;
    PAINTSTRUCT ps{};
    HDC target = BeginPaint(hwnd, &ps);
    RECT rect{};
    GetClientRect(hwnd, &rect);
    BufferedPaint buffer(target, rect);
    PaintComboClosed(hwnd, buffer.DC());
    buffer.Commit();
    EndPaint(hwnd, &ps);
    return 0;
  }
  case WM_ERASEBKGND:
    return 1;
  case CB_SETCURSEL: {
    if (SendMessageW(hwnd, CB_GETCURSEL, 0, 0) == static_cast<LRESULT>(wParam))
      return wParam;
    LRESULT result = DefSubclassProc(hwnd, msg, wParam, lParam);
    if (!Ui().languageUpdateActive) {
      RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_NOERASE);
    }
    return result;
  }
  case WM_SETFOCUS:
  case WM_KILLFOCUS:
  case WM_ENABLE:
  case WM_THEMECHANGED: {
    LRESULT result = DefSubclassProc(hwnd, msg, wParam, lParam);
    InvalidateRect(hwnd, nullptr, FALSE);
    return result;
  }
  case WM_APP_ANIMATION_TICK: {
    AcknowledgeAnimationTick(hwnd);
    RedrawAnimatedControl(hwnd);
    return 0;
  }
  }
  return DefSubclassProc(hwnd, msg, wParam, lParam);
}

void ShowThemedComboPopup(HWND combo) {
  if (!IsWindowEnabled(combo) || GetPropW(combo, L"Attendance.ComboPopupOpen"))
    return;
  int count = (int)SendMessageW(combo, CB_GETCOUNT, 0, 0);
  if (count <= 0)
    return;
  std::vector<ThemedMenuItem> items;
  items.reserve(count);
  for (int index = 0; index < count; ++index) {
    int length = (int)SendMessageW(combo, CB_GETLBTEXTLEN, index, 0);
    if (length < 0)
      return;
    std::wstring text((size_t)length + 1, L'\0');
    SendMessageW(combo, CB_GETLBTEXT, index, (LPARAM)text.data());
    text.resize(length);
    items.push_back({index + 1, std::move(text), false});
  }
  SetFocus(combo);
  RemovePropW(combo, L"Attendance.ComboFocusMoved");
  SetPropW(combo, L"Attendance.ComboPopupOpen", (HANDLE)1);
  NotifyWinEvent(EVENT_OBJECT_STATECHANGE, combo, OBJID_CLIENT, CHILDID_SELF);
  HWND parent = GetParent(combo);
  int id = GetDlgCtrlID(combo);
  StartAnimation(combo, AnimChannel::ComboOpen, 1, Visual::OpenMs);
  SendMessageW(parent, WM_COMMAND, MAKEWPARAM(id, CBN_DROPDOWN), (LPARAM)combo);
  if(!IsWindow(combo) || !IsWindow(parent)) return;
  int selected = ShowThemedPopupMenu(
      combo, items, {true, (int)SendMessageW(combo, CB_GETCURSEL, 0, 0)});
  if (!IsWindow(combo))
    return;
  RemovePropW(combo, L"Attendance.ComboPopupOpen");
  NotifyWinEvent(EVENT_OBJECT_STATECHANGE, combo, OBJID_CLIENT, CHILDID_SELF);
  // Commit against the same item list before a deferred font-cache refresh.
  if (selected > 0)
    NotifyComboSelection(combo, selected - 1);
  if(!IsWindow(combo) || !IsWindow(parent)) return;
  SendMessageW(parent, WM_COMMAND,
               MAKEWPARAM(id, selected > 0 ? CBN_SELENDOK : CBN_SELENDCANCEL),
               (LPARAM)combo);
  SendMessageW(parent, WM_COMMAND, MAKEWPARAM(id, CBN_CLOSEUP), (LPARAM)combo);
  if (!RemovePropW(combo, L"Attendance.ComboFocusMoved") &&
      IsWindowVisible(combo) && IsWindowEnabled(combo))
    SetFocus(combo);
}

void ApplyComboDropDownTheme(HWND combo) {
  if (!combo)
    return;
  COMBOBOXINFO info{};
  info.cbSize = sizeof(info);
  if (!GetComboBoxInfo(combo, &info))
    return;

  ApplyNativeControlTheme(combo);
  if ((GetWindowLongPtrW(combo, GWL_STYLE) & 3) == CBS_DROPDOWNLIST)
    return;
  if (info.hwndItem)
    ApplyNativeControlTheme(info.hwndItem);
  if (info.hwndList) {
    ApplyNativeControlTheme(info.hwndList);
    InvalidateRect(info.hwndList, nullptr, FALSE);
    RedrawWindow(info.hwndList, nullptr, nullptr,
                 RDW_INVALIDATE | RDW_FRAME | RDW_NOERASE);
  }
}

void EnableComboPaint(HWND combo) {
  if (!combo)
    return;
  SetWindowSubclass(combo, ComboPaintProc, 5, 0);
  ApplyComboDropDownTheme(combo);
}

} // namespace attendance
