#include "ui/settings_window.h"
#include "animation/metrics.h"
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
#include "ui/settings_internal.h"
#include "ui/state.h"
#include "ui/table.h"
#include "ui/theme.h"
#include "ui/title_bar.h"
#include <memory>

namespace attendance {

HWND SettingsControl(HWND window, int id) {
  if (HWND direct = GetDlgItem(window, id))
    return direct;
  HWND content = (HWND)GetPropW(window, L"Attendance.SettingsContent");
  return content ? GetDlgItem(content, id) : nullptr;
}

bool IsSettingsControl(HWND control) {
  return Ui().settingsWindow && control &&
         IsChild(Ui().settingsWindow, control);
}

void ResetAppearanceValues() {
  Settings().theme = UiTheme::Dark;
  Settings().accentTone = AccentTone::Neutral;
  Settings().textScale = TextScale::Standard;
  Settings().layoutDensity = LayoutDensity::Comfortable;
  Settings().showStatsCards = true;
  Settings().showFooterHint = true;
  Settings().showTableGrid = true;
  Settings().autosaveIntervalSeconds = 30;
  Settings().scrollAnimationFps.store(60);
  SignalAnimationScheduler();
}

static void FinishSettingsClose(HWND hwnd) {
  SetPropW(hwnd, L"Attendance.SettingsHidden", (HANDLE)1);
  RemoveAnimationState(hwnd);
  // Remove the transient style before the final native hide. Changing the
  // style afterwards can re-show an owned window on activation.
  ApplyWindowOpacity(hwnd, 255);
  SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
               SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                   SWP_NOOWNERZORDER | SWP_NOACTIVATE);
  if (IsWindowVisible(hwnd))
    ShowWindow(hwnd, SW_HIDE);
  Ui().settingsClosing = false;
  if (IsWindowVisible(Ui().hwnd))
    SetFocus(Ui().hwnd);
}

LRESULT CALLBACK SettingsProc(HWND hwnd, UINT msg, WPARAM wParam,
                              LPARAM lParam) {
  switch (msg) {
  case WM_CREATE:
    return CreateSettingsFields(hwnd);
  case WM_SIZE:
    if (wParam != SIZE_MINIMIZED)
      ResizeSettingsLayout(hwnd);
    return 0;
  case WM_VSCROLL: {
    SCROLLINFO info{sizeof(info)};
    info.fMask = SIF_ALL;
    GetScrollInfo(hwnd, SB_VERT, &info);
    int next = (int)Ui().settingsScrollTarget;
    bool smooth = true;
    switch (LOWORD(wParam)) {
    case SB_LINEUP:
      next -= 40;
      break;
    case SB_LINEDOWN:
      next += 40;
      break;
    case SB_PAGEUP:
      next -= (int)info.nPage;
      break;
    case SB_PAGEDOWN:
      next += (int)info.nPage;
      break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION:
      next = info.nTrackPos;
      smooth = false;
      break;
    case SB_TOP:
      next = 0;
      break;
    case SB_BOTTOM:
      next = info.nMax;
      break;
    default:
      return 0;
    }
    ScrollSettingsTo(hwnd, next, smooth);
    return 0;
  }
  case WM_MOUSEWHEEL:
    ScrollSettingsTo(
        hwnd,
        (int)Ui().settingsScrollTarget -
            (int)std::lround(GET_WHEEL_DELTA_WPARAM(wParam) / 120.0 * 120),
        true);
    return 0;
  case WM_COMMAND:
    if (LOWORD(wParam) == IDC_SETTINGS_SCROLL_FPS &&
        HIWORD(wParam) == EN_KILLFOCUS) {
      if (!Ui().settingsClosing) {
        NormalizeScrollFrameRateInput(hwnd);
        SaveSettingsWithFeedback(hwnd);
      }
      return 0;
    }
    if (HIWORD(wParam) == CBN_DROPDOWN) {
      StartAnimation((HWND)lParam, AnimChannel::ComboOpen, 1.0, Visual::OpenMs);
      return 0;
    }
    if (HIWORD(wParam) == CBN_CLOSEUP) {
      StartAnimation((HWND)lParam, AnimChannel::ComboOpen, 0.0, 220);
      if (LOWORD(wParam) == IDC_SETTINGS_FONT &&
          Fonts().fontComboRefreshPending) {
        ApplyFontListToSettings(hwnd);
      }
      return 0;
    }
    if (LOWORD(wParam) == IDC_SETTINGS_LANGUAGE &&
        HIWORD(wParam) == CBN_SELCHANGE) {
      CommitComboSelectionNow((HWND)lParam);
      int language = (int)SendMessageW((HWND)lParam, CB_GETCURSEL, 0, 0);
      if (language >= 0 &&
          language <= (int)UiLanguage::ChineseTraditionalHongKong &&
          Settings().language != (UiLanguage)language) {
        Settings().language = (UiLanguage)language;
        ApplyLanguageAtomically(hwnd);
        SaveSettingsWithFeedback(hwnd);
      }
      return 0;
    }
    if (LOWORD(wParam) == IDC_SETTINGS_FONT &&
        HIWORD(wParam) == CBN_SELCHANGE) {
      CommitComboSelectionNow((HWND)lParam);
      ApplySettingsFromWindow(hwnd);
      return 0;
    }
    if ((LOWORD(wParam) == IDC_SETTINGS_ANIMATION_LEVEL ||
         LOWORD(wParam) == IDC_SETTINGS_PARTICLE_LEVEL ||
         LOWORD(wParam) == IDC_SETTINGS_REPORT_TEMPLATE ||
         LOWORD(wParam) == IDC_SETTINGS_THEME ||
         LOWORD(wParam) == IDC_SETTINGS_ACCENT ||
         LOWORD(wParam) == IDC_SETTINGS_TEXT_SCALE ||
         LOWORD(wParam) == IDC_SETTINGS_DENSITY ||
         LOWORD(wParam) == IDC_SETTINGS_AUTOSAVE_INTERVAL) &&
        HIWORD(wParam) == CBN_SELCHANGE) {
      CommitComboSelectionNow((HWND)lParam);
      ApplySettingsFromWindow(hwnd);
      return 0;
    }
    if ((LOWORD(wParam) == IDC_SETTINGS_PARTICLES ||
         LOWORD(wParam) == IDC_SETTINGS_RISK_ALERTS ||
         LOWORD(wParam) == IDC_SETTINGS_AUTOSAVE_PROMPT ||
         LOWORD(wParam) == IDC_SETTINGS_COMMAND_PALETTE ||
         LOWORD(wParam) == IDC_SETTINGS_ADVANCED_FILTER ||
         LOWORD(wParam) == IDC_SETTINGS_SMOOTH_SCROLL) &&
        HIWORD(wParam) == BN_CLICKED) {
      int id = LOWORD(wParam);
      HWND toggle = SettingsControl(hwnd, id);
      bool *value = FindSettingToggleValue(id);
      if (!value)
        return 0;
      *value = !*value;
      bool checked = *value;
      SendMessageW(toggle, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED,
                   0);
      if (id == IDC_SETTINGS_PARTICLES) {
        EnableWindow(SettingsControl(hwnd, IDC_SETTINGS_PARTICLE_LEVEL),
                     checked ? TRUE : FALSE);
      }
      if (id == IDC_SETTINGS_SMOOTH_SCROLL && !checked) {
        StopSmoothScrollingNow();
      }
      if (id == IDC_SETTINGS_ADVANCED_FILTER || id == IDC_SETTINGS_RISK_ALERTS)
        RefreshList();
      if (id == IDC_SETTINGS_SMOOTH_SCROLL && !checked)
        ScrollSettingsTo(hwnd, (int)Ui().settingsScrollTarget, false);
      if (Settings().animationLevel == AnimationLevel::Off)
        RemoveAnimationState(hwnd);
      SaveSettingsWithFeedback(hwnd);
      InvalidateRect(toggle, nullptr, FALSE);
      return 0;
    }
    if ((LOWORD(wParam) == IDC_SETTINGS_SHOW_STATS ||
         LOWORD(wParam) == IDC_SETTINGS_SHOW_HINT ||
         LOWORD(wParam) == IDC_SETTINGS_TABLE_GRID) &&
        HIWORD(wParam) == BN_CLICKED) {
      int id = LOWORD(wParam);
      bool *value = FindSettingToggleValue(id);
      if (!value)
        return 0;
      *value = !*value;
      bool checked = *value;
      SendMessageW((HWND)lParam, BM_SETCHECK,
                   checked ? BST_CHECKED : BST_UNCHECKED, 0);
      if (id == IDC_SETTINGS_TABLE_GRID && Ui().list) {
        ListView_SetExtendedListViewStyleEx(Ui().list, LVS_EX_GRIDLINES, 0);
        InvalidateRect(Ui().list, nullptr, FALSE);
      } else if (Ui().hwnd) {
        RedrawScope redraw(Ui().hwnd);
        if (id == IDC_SETTINGS_SHOW_STATS) {
          for (int card : {IDC_STAT_TOTAL, IDC_STAT_ATTENDANCE, IDC_STAT_ISSUES,
                           IDC_STAT_VISIBLE})
            ShowWindow(SettingsControl(Ui().hwnd, card),
                       checked ? SW_SHOW : SW_HIDE);
        } else
          ShowWindow(SettingsControl(Ui().hwnd, IDC_HINT),
                     checked ? SW_SHOW : SW_HIDE);
        ResizeLayout(Ui().hwnd);
      }
      SaveSettingsWithFeedback(hwnd);
      InvalidateRect((HWND)lParam, nullptr, FALSE);
      return 0;
    }
    if (LOWORD(wParam) == IDC_SETTINGS_RETRY) {
      SaveSettingsWithFeedback(hwnd);
      return 0;
    }
    if (LOWORD(wParam) == IDC_SETTINGS_CLOSE) {
      HideSettingsWindow();
      return 0;
    }
    if (LOWORD(wParam) == IDC_SETTINGS_RESET) {
      std::wstring resetMsg =
          Tr(L"Reset all settings? Attendance files will not be deleted.",
             L"重置所有设置？考勤文件不会被删除。");
      std::wstring resetTitle =
          Tr(L"Reset Settings", L"\u91cd\u7f6e\u8bbe\u7f6e");
      if (ThemedMessageBox(hwnd, resetMsg, resetTitle, true) == IDYES) {
        UiTheme previousTheme = Settings().theme;
        auto operation =
            BeginOperation(SettingsControl(hwnd, IDC_SETTINGS_RESET),
                           Tr(L"Reset All Settings", L"重置所有设置"));
        if (!ResetSettings()) {
          FinishOperation(operation, OperationPhase::Failure,
                          Tr(L"Could not save the settings file. Existing "
                             L"settings were kept.",
                             L"无法保存配置文件，已保留原设置。"));
          return 0;
        }
        SetSettingsSaveResult(true);
        if (previousTheme != UiTheme::Dark || Ui().themeTransition.active) {
          BeginThemeTransition(UiTheme::Dark);
          ApplyVisualSettings(true);
        } else {
          ApplyVisualSettings();
        }
        EnumChildWindows(hwnd, ApplyFontToChild, 0);
        SendMessageW(SettingsControl(hwnd, IDC_SETTINGS_TITLE), WM_SETFONT,
                     (WPARAM)Ui().titleFont, TRUE);
        ApplySettingsLanguage(hwnd);
        ResizeSettingsLayout(hwnd);
        RefreshList();
        FinishOperation(operation, OperationPhase::Success,
                        Tr(L"Settings reset successfully.", L"设置已重置。"));
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    }
    break;
  case WM_MEASUREITEM: {
    auto *measure = reinterpret_cast<MEASUREITEMSTRUCT *>(lParam);
    if (measure->CtlType == ODT_COMBOBOX) {
      measure->itemHeight = ComboItemHeight();
      return TRUE;
    }
    break;
  }
  case WM_DRAWITEM: {
    auto *draw = reinterpret_cast<DRAWITEMSTRUCT *>(lParam);
    if (DrawComboItem(draw))
      return TRUE;
    if (DrawParticleToggleItem(draw))
      return TRUE;
    if (DrawButtonItem(draw))
      return TRUE;
    break;
  }
  case WM_PAINT: {
    WorkSample paintSample;
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd, &ps);
    PaintAppBackground(hwnd, hdc);
    EndPaint(hwnd, &ps);
    return 0;
  }
  case WM_CTLCOLORSTATIC: {
    HDC hdc = (HDC)wParam;
    HWND control = (HWND)lParam;
    int id = GetDlgCtrlID(control);
    SetTextColor(hdc,
                 id == IDC_SETTINGS_TITLE ? Ui().COLOR_TEXT : Ui().COLOR_MUTED);
    SetBkMode(hdc, OPAQUE);
    SetBkColor(hdc, Ui().COLOR_BG);
    return (LRESULT)Ui().bgBrush;
  }
  case WM_CTLCOLORBTN: {
    HDC hdc = (HDC)wParam;
    SetTextColor(hdc, Ui().COLOR_TEXT);
    SetBkMode(hdc, TRANSPARENT);
    return (LRESULT)Ui().bgBrush;
  }
  case WM_CTLCOLOREDIT:
  case WM_CTLCOLORLISTBOX: {
    HDC hdc = (HDC)wParam;
    SetTextColor(hdc, Ui().COLOR_TEXT);
    SetBkColor(hdc, Ui().COLOR_INPUT);
    return (LRESULT)Ui().inputBrush;
  }
  case WM_ERASEBKGND:
    return 1;
  case WM_KEYDOWN:
    if (wParam == VK_ESCAPE) {
      const int comboIds[] = {
          IDC_SETTINGS_LANGUAGE,        IDC_SETTINGS_FONT,
          IDC_SETTINGS_ANIMATION_LEVEL, IDC_SETTINGS_PARTICLE_LEVEL,
          IDC_SETTINGS_REPORT_TEMPLATE, IDC_SETTINGS_THEME,
          IDC_SETTINGS_ACCENT,          IDC_SETTINGS_TEXT_SCALE,
          IDC_SETTINGS_DENSITY,         IDC_SETTINGS_AUTOSAVE_INTERVAL};
      for (int id : comboIds) {
        HWND combo = SettingsControl(hwnd, id);
        if (combo && SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0)) {
          SendMessageW(combo, CB_SHOWDROPDOWN, FALSE, 0);
          return 0;
        }
      }
      HideSettingsWindow();
      return 0;
    }
    break;
  case WM_APP_ANIMATION_TICK: {
    AcknowledgeAnimationTick(hwnd);
    if (!IsWindowVisible(hwnd))
      return 0;
    AdvanceSettingsScroll();
    double reveal = GetAnimationValue(hwnd, AnimChannel::Reveal, 1);
    ApplyWindowOpacity(hwnd, (BYTE)std::lround(reveal * 255));
    ResizeSettingsLayout(hwnd);
    return 0;
  }
  case WM_SETREDRAW:
    // A late redraw transaction must not make a cached hidden dialog visible.
    if (wParam && GetPropW(hwnd, L"Attendance.SettingsHidden"))
      return 0;
    break;
  case WM_APP_ANIMATION_DONE:
    if (Ui().settingsClosing && (UINT_PTR)lParam == Ui().settingsCloseSerial) {
      FinishSettingsClose(hwnd);
    }
    return 0;
  case WM_CLOSE:
    HideSettingsWindow();
    return 0;
  case WM_DESTROY:
    Ui().settingsClosing = true;
    RemovePropW(hwnd, L"Attendance.SettingsContent");
    RemovePropW(hwnd, L"Attendance.SettingsViewport");
    RemoveAnimationState(hwnd);
    Ui().settingsWindow = nullptr;
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

HWND EnsureSettingsWindowCreated() {
  if (Ui().settingsWindow && IsWindow(Ui().settingsWindow))
    return Ui().settingsWindow;
  HINSTANCE instance = GetModuleHandleW(nullptr);
  const wchar_t *className = L"AttendanceSettingsWindow";
  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.style = 0;
    wc.lpfnWndProc = SettingsProc;
    wc.hInstance = instance;
    wc.lpszClassName = className;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    RegisterClassW(&wc);
    registered = true;
  }

  std::wstring settingsTitle = Tr(L"Settings", L"\u8bbe\u7f6e");
  Ui().settingsWindow = CreateWindowExW(
      WS_EX_CONTROLPARENT, className, settingsTitle.c_str(),
      WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN | WS_VSCROLL,
      CW_USEDEFAULT, CW_USEDEFAULT, 560, 730, Ui().hwnd, nullptr, instance,
      nullptr);
  RECT work{};
  MONITORINFO monitor{sizeof(monitor)};
  GetMonitorInfoW(MonitorFromWindow(Ui().hwnd, MONITOR_DEFAULTTONEAREST),
                  &monitor);
  work = monitor.rcWork;
  SetWindowPos(
      Ui().settingsWindow, nullptr, 0, 0,
      std::min(1040, std::max(320, (int)(work.right - work.left) - 16)),
      std::min(860, std::max(320, (int)(work.bottom - work.top) - 16)),
      SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
  SetPropW(Ui().settingsWindow, L"Attendance.SettingsHidden", (HANDLE)1);
  // WM_CREATE runs before CreateWindowEx returns the cached window handle.
  // Initialize conditional controls now that SetSettingsSaveResult can find it.
  SetSettingsSaveResult(!Ui().settingsSaveFailed);
  ApplyWindowAppearance(Ui().settingsWindow);
  ApplyThemedControls(Ui().settingsWindow);
  CenterOwnedWindow(Ui().settingsWindow, Ui().hwnd);
  return Ui().settingsWindow;
}

void SyncSettingsWindowState(HWND hwnd) {
  if (!hwnd || !IsWindow(hwnd))
    return;
  RedrawScope redraw(hwnd);
  for (const auto &binding : SettingToggleBindings()) {
    SendMessageW(SettingsControl(hwnd, binding.id), BM_SETCHECK,
                 *binding.value ? BST_CHECKED : BST_UNCHECKED, 0);
  }
  FillSettingsCombos(hwnd, false);
  SetText(SettingsControl(hwnd, IDC_SETTINGS_SCROLL_FPS),
          std::to_wstring(Settings().scrollAnimationFps.load()));
  EnableWindow(SettingsControl(hwnd, IDC_SETTINGS_PARTICLE_LEVEL),
               Settings().particlesEnabled ? TRUE : FALSE);
  ResizeSettingsLayout(hwnd);
  ApplyFontListToSettings(hwnd);
}

void PrewarmSettingsWindow() { EnsureSettingsWindowCreated(); }

void HideSettingsWindow() {
  if (!Ui().settingsWindow || !IsWindow(Ui().settingsWindow))
    return;
  const int comboIds[] = {
      IDC_SETTINGS_LANGUAGE,        IDC_SETTINGS_FONT,
      IDC_SETTINGS_ANIMATION_LEVEL, IDC_SETTINGS_PARTICLE_LEVEL,
      IDC_SETTINGS_REPORT_TEMPLATE, IDC_SETTINGS_THEME,
      IDC_SETTINGS_ACCENT,          IDC_SETTINGS_TEXT_SCALE,
      IDC_SETTINGS_DENSITY,         IDC_SETTINGS_AUTOSAVE_INTERVAL};
  for (int id : comboIds) {
    HWND combo = SettingsControl(Ui().settingsWindow, id);
    if (combo)
      SendMessageW(combo, CB_SHOWDROPDOWN, FALSE, 0);
  }
  HWND hwnd = Ui().settingsWindow;
  if (!IsWindowVisible(hwnd) || Ui().settingsClosing)
    return;
  NormalizeScrollFrameRateInput(hwnd);
  SaveSettingsWithFeedback(hwnd);
  Ui().settingsScrollStartMs = 0;
  Ui().settingsClosing = true;
  double visible = GetAnimationValue(hwnd, AnimChannel::Reveal, 1);
  if (Settings().animationLevel != AnimationLevel::Off && visible > .001)
    ApplyWindowOpacity(hwnd, (BYTE)std::lround(visible * 255));
  ++Ui().settingsCloseSerial;
  StartAnimation(hwnd, AnimChannel::Reveal, 0, Visual::CloseMs, true,
                 Ui().settingsCloseSerial);
  if (Settings().animationLevel == AnimationLevel::Off || visible <= .001) {
    FinishSettingsClose(hwnd);
  }
}

void ShowSettingsWindow() {
  HWND settings = EnsureSettingsWindowCreated();
  if (!settings)
    return;
  if (IsWindowVisible(settings)) {
    if (Ui().settingsClosing) {
      Ui().settingsClosing = false;
      StartAnimation(settings, AnimChannel::Reveal, 1, Visual::OpenMs);
    }
    SetForegroundWindow(settings);
    return;
  }
  if (Settings().animationLevel != AnimationLevel::Off)
    ApplyWindowOpacity(settings, 0);
  RemovePropW(settings, L"Attendance.SettingsHidden");
  SendMessageW(settings, WM_SETREDRAW, TRUE, 0);
  ShowWindow(settings, SW_HIDE);
  Ui().settingsClosing = false;
  Ui().settingsScrollY = 0;
  Ui().settingsScrollCurrent = Ui().settingsScrollStart =
      Ui().settingsScrollTarget = 0;
  Ui().settingsScrollStartMs = 0;
  RemoveAnimationState(settings);
  SyncSettingsWindowState(settings);
  StartWindowReveal(settings, Visual::OpenMs);
  ApplyWindowOpacity(
      settings, Settings().animationLevel == AnimationLevel::Off ? 255 : 0);
  ShowWindow(Ui().settingsWindow, SW_SHOW);
  RedrawWindow(Ui().settingsWindow, nullptr, nullptr,
               RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE | RDW_UPDATENOW);
  SetForegroundWindow(Ui().settingsWindow);
}

} // namespace attendance
