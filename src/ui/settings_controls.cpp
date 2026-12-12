#include "animation/metrics.h"
#include "ui/settings_internal.h"
#include "ui/settings_window.h"
#include "animation/scheduler.h"
#include "core/constants.h"
#include "core/text.h"
#include "localization/strings.h"
#include "settings/font_state.h"
#include "settings/fonts.h"
#include "settings/preferences.h"
#include "settings/state.h"
#include "settings/toggles.h"
#include "ui/appearance.h"
#include "ui/combobox.h"
#include "ui/common.h"
#include "ui/controls.h"
#include "ui/dialogs.h"
#include "ui/drawing.h"
#include "ui/feedback.h"
#include "ui/layout.h"
#include "ui/motion.h"
#include "ui/redraw.h"
#include "ui/roll_call.h"
#include "ui/state.h"
#include "ui/table.h"
#include "ui/theme.h"
#include "ui/title_bar.h"
#include <memory>

namespace attendance {

namespace {
LRESULT CALLBACK SettingsPaneProc(HWND window, UINT message, WPARAM wParam,
                                  LPARAM lParam) {
  HWND owner = (HWND)GetWindowLongPtrW(window, GWLP_USERDATA);
  if (message == WM_NCCREATE) {
    auto *create = (CREATESTRUCTW *)lParam;
    SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)create->lpCreateParams);
    return TRUE;
  }
  switch (message) {
  case WM_COMMAND:
  case WM_NOTIFY:
  case WM_DRAWITEM:
  case WM_MEASUREITEM:
  case WM_CTLCOLORSTATIC:
  case WM_CTLCOLOREDIT:
  case WM_CTLCOLORBTN:
  case WM_CTLCOLORLISTBOX:
  case WM_MOUSEWHEEL:
    return SendMessageW(owner, message, wParam, lParam);
  case WM_PAINT: {
    WorkSample paintSample;
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(window, &paint);
    BufferedPaint buffer(dc, paint.rcPaint);
    FillRect(buffer.DC(), &paint.rcPaint, Ui().bgBrush);
    buffer.Commit();
    EndPaint(window, &paint);
    return 0;
  }
  case WM_ERASEBKGND:
    return 1;
  }
  return DefWindowProcW(window, message, wParam, lParam);
}

bool CreateSettingsPanes(HWND owner) {
  std::vector<HWND> fields;
  for (HWND child = GetWindow(owner, GW_CHILD); child;
       child = GetWindow(child, GW_HWNDNEXT)) {
    int id = GetDlgCtrlID(child);
    if (id != IDC_SETTINGS_TITLE && id != IDC_SETTINGS_RESET &&
        id != IDC_SETTINGS_CLOSE && id != IDC_SETTINGS_SAVE_STATUS &&
        id != IDC_SETTINGS_RETRY)
      fields.push_back(child);
  }
  WNDCLASSW type{};
  type.hInstance = GetModuleHandleW(nullptr);
  type.lpfnWndProc = SettingsPaneProc;
  type.lpszClassName = L"AttendanceSettingsPane";
  type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  RegisterClassW(&type);
  DWORD style = WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
  HWND viewport =
      CreateWindowExW(WS_EX_CONTROLPARENT, type.lpszClassName, L"", style, 0, 0,
                      1, 1, owner, (HMENU)4090, type.hInstance, owner);
  if (!viewport)
    return false;
  HWND content =
      CreateWindowExW(WS_EX_CONTROLPARENT, type.lpszClassName, L"", style, 0, 0,
                      1, 1, viewport, (HMENU)4091, type.hInstance, owner);
  if (!content) {
    DestroyWindow(viewport);
    return false;
  }
  if (!SetPropW(owner, L"Attendance.SettingsViewport", viewport) ||
      !SetPropW(owner, L"Attendance.SettingsContent", content)) {
    RemovePropW(owner, L"Attendance.SettingsViewport");
    RemovePropW(owner, L"Attendance.SettingsContent");
    DestroyWindow(viewport);
    return false;
  }
  HWND after = HWND_TOP;
  for (HWND field : fields) {
    SetParent(field, content);
    SetWindowPos(field, after, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOREDRAW);
    after = field;
  }
  SetWindowPos(viewport, HWND_TOP, 0, 0, 0, 0,
               SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOREDRAW);
  return true;
}
} // namespace


LRESULT CreateSettingsFields(HWND hwnd) {
    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_TITLE);
    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_LANG_LABEL);
    MakeSettingsControl(hwnd, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                            WS_VSCROLL | WS_TABSTOP,
                        IDC_SETTINGS_LANGUAGE);
    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_FONT_LABEL);
    MakeSettingsControl(hwnd, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                            WS_VSCROLL | WS_TABSTOP,
                        IDC_SETTINGS_FONT);
    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_ANIMATION_LABEL);
    MakeSettingsControl(hwnd, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                            WS_VSCROLL | WS_TABSTOP,
                        IDC_SETTINGS_ANIMATION_LEVEL);
    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_PARTICLE_LABEL);
    MakeSettingsControl(hwnd, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                            WS_VSCROLL | WS_TABSTOP,
                        IDC_SETTINGS_PARTICLE_LEVEL);
    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_REPORT_LABEL);
    MakeSettingsControl(hwnd, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                            WS_VSCROLL | WS_TABSTOP,
                        IDC_SETTINGS_REPORT_TEMPLATE);
    MakeSettingsControl(hwnd, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_PARTICLES);
    MakeSettingsControl(hwnd, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_RISK_ALERTS);
    MakeSettingsControl(hwnd, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_AUTOSAVE_PROMPT);
    MakeSettingsControl(hwnd, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_COMMAND_PALETTE);
    MakeSettingsControl(hwnd, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_ADVANCED_FILTER);
    MakeSettingsControl(hwnd, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_SMOOTH_SCROLL);

    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_THEME_LABEL);
    MakeSettingsControl(hwnd, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                            WS_VSCROLL | WS_TABSTOP,
                        IDC_SETTINGS_THEME);
    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_ACCENT_LABEL);
    MakeSettingsControl(hwnd, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                            WS_VSCROLL | WS_TABSTOP,
                        IDC_SETTINGS_ACCENT);
    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_TEXT_SCALE_LABEL);
    MakeSettingsControl(hwnd, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                            WS_VSCROLL | WS_TABSTOP,
                        IDC_SETTINGS_TEXT_SCALE);
    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_DENSITY_LABEL);
    MakeSettingsControl(hwnd, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                            WS_VSCROLL | WS_TABSTOP,
                        IDC_SETTINGS_DENSITY);
    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_AUTOSAVE_LABEL);
    MakeSettingsControl(hwnd, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                            WS_VSCROLL | WS_TABSTOP,
                        IDC_SETTINGS_AUTOSAVE_INTERVAL);
    MakeSettingsControl(hwnd, L"STATIC", L"", 0, IDC_SETTINGS_SCROLL_FPS_LABEL);
    HWND scrollFps = MakeSettingsControl(
        hwnd, L"EDIT", L"60", ES_NUMBER | ES_AUTOHSCROLL | WS_TABSTOP,
        IDC_SETTINGS_SCROLL_FPS);
    MakeSettingsControl(hwnd, L"STATIC", L"FPS", SS_CENTERIMAGE,
                        IDC_SETTINGS_SCROLL_FPS_UNIT);
    SendMessageW(scrollFps, EM_SETLIMITTEXT, 3, 0);
    ConfigureEditMetrics(scrollFps);
    MakeSettingsControl(hwnd, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_SHOW_STATS);
    MakeSettingsControl(hwnd, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_SHOW_HINT);
    MakeSettingsControl(hwnd, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_TABLE_GRID);
    MakeSettingsControl(hwnd, L"BUTTON", L"",
                        BS_PUSHBUTTON | BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_RESET);
    MakeSettingsControl(hwnd, L"BUTTON", L"",
                        BS_PUSHBUTTON | BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_CLOSE);
    // Tab follows the same row-major order as the unified form.
    HWND after = HWND_TOP;
    for (int id : {IDC_SETTINGS_LANGUAGE,        IDC_SETTINGS_FONT,
                   IDC_SETTINGS_THEME,           IDC_SETTINGS_ACCENT,
                   IDC_SETTINGS_TEXT_SCALE,      IDC_SETTINGS_DENSITY,
                   IDC_SETTINGS_ANIMATION_LEVEL, IDC_SETTINGS_PARTICLE_LEVEL,
                   IDC_SETTINGS_REPORT_TEMPLATE, IDC_SETTINGS_AUTOSAVE_INTERVAL,
                   IDC_SETTINGS_SCROLL_FPS,      IDC_SETTINGS_PARTICLES,
                   IDC_SETTINGS_SMOOTH_SCROLL,   IDC_SETTINGS_SHOW_STATS,
                   IDC_SETTINGS_SHOW_HINT,       IDC_SETTINGS_TABLE_GRID,
                   IDC_SETTINGS_RISK_ALERTS,     IDC_SETTINGS_AUTOSAVE_PROMPT,
                   IDC_SETTINGS_COMMAND_PALETTE, IDC_SETTINGS_ADVANCED_FILTER,
                   IDC_SETTINGS_RESET,           IDC_SETTINGS_CLOSE}) {
      HWND control = SettingsControl(hwnd, id);
      SetWindowPos(control, after, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOREDRAW);
      after = control;
    }
    SendMessageW(SettingsControl(hwnd, IDC_SETTINGS_TITLE), WM_SETFONT,
                 (WPARAM)Ui().titleFont, TRUE);
    MakeSettingsControl(hwnd, L"STATIC", L"", SS_LEFT | SS_NOPREFIX,
                        IDC_SETTINGS_SAVE_STATUS);
    MakeSettingsControl(hwnd, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP,
                        IDC_SETTINGS_RETRY);
    MakeSettingsControl(hwnd, L"STATIC", L"", SS_LEFT | SS_NOPREFIX,
                        IDC_SETTINGS_FONT_LOADING);
    if (!CreateSettingsPanes(hwnd))
      return -1;
    ApplySettingsLanguage(hwnd);
    ResizeSettingsLayout(hwnd);
    return 0;
  }

} // namespace attendance
