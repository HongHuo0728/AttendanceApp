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
#include "ui/settings_window.h"
#include "ui/state.h"
#include "ui/table.h"
#include "ui/theme.h"
#include "ui/title_bar.h"
#include <memory>

namespace attendance {
namespace {
struct SettingsPlacement {
  int id, x, y, w, h, group;
};
struct SettingsLayoutCache {
  HWND window = nullptr;
  HFONT font = nullptr;
  int width = 0, height = 0, contentEnd = 0;
  UiLanguage language = UiLanguage::English;
  TextScale scale = TextScale::Standard;
  LayoutDensity density = LayoutDensity::Comfortable;
  bool failed = false;
  std::vector<SettingsPlacement> placements;
  struct Applied {
    HWND control = nullptr;
    int x = 0, top = 0, width = 0, height = 0;
  };
  std::vector<Applied> applied;
  RECT viewportBounds{};
  int contentWidth = -1, contentHeight = -1, contentY = INT_MIN;
  double itemsProgress = -1;
  int scrollMaximum = -1, scrollPage = -1, scrollPosition = -1;
} settingsLayout;
void PositionSettingsContent(HWND hwnd,
                             const std::vector<SettingsPlacement> &placements,
                             int contentEnd) {
  HWND viewport = (HWND)GetPropW(hwnd, L"Attendance.SettingsViewport");
  HWND content = (HWND)GetPropW(hwnd, L"Attendance.SettingsContent");
  if (!viewport || !content)
    return;
  int bodyH = std::max(1, Ui().settingsBodyBottom - Ui().settingsBodyTop);
  int maximum = std::max(0, contentEnd + 16 - bodyH);
  Ui().settingsScrollY = std::clamp(Ui().settingsScrollY, 0, maximum);
  Ui().settingsScrollCurrent =
      std::clamp(Ui().settingsScrollCurrent, 0.0, (double)maximum);
  Ui().settingsScrollTarget =
      std::clamp(Ui().settingsScrollTarget, 0.0, (double)maximum);
  RECT bounds{0, Ui().settingsBodyTop, settingsLayout.width,
              Ui().settingsBodyBottom};
  if (!EqualRect(&bounds, &settingsLayout.viewportBounds)) {
    SetWindowPos(viewport, nullptr, 0, bounds.top, bounds.right, bodyH,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    settingsLayout.viewportBounds = bounds;
  }
  int height = std::max(bodyH, contentEnd + 16);
  bool resized = settingsLayout.contentWidth != bounds.right ||
                 settingsLayout.contentHeight != height;
  if (resized || settingsLayout.contentY != -Ui().settingsScrollY) {
    // Native parent clipping and one move replace per-field regions and moves.
    SetWindowPos(content, nullptr, 0, -Ui().settingsScrollY, bounds.right,
                 height,
                 SWP_NOZORDER | SWP_NOACTIVATE | (resized ? 0 : SWP_NOSIZE));
    settingsLayout.contentWidth = bounds.right;
    settingsLayout.contentHeight = height;
    settingsLayout.contentY = -Ui().settingsScrollY;
  }
  double itemsProgress = Settings().animationLevel == AnimationLevel::Advanced
                             ? GetAnimationValue(hwnd, AnimChannel::Items, 1)
                             : 1;
  if (settingsLayout.applied.empty() ||
      itemsProgress != settingsLayout.itemsProgress) {
    settingsLayout.itemsProgress = itemsProgress;
    if (settingsLayout.applied.size() != placements.size())
      settingsLayout.applied.resize(placements.size());
    std::vector<size_t> moved;
    HDWP batch = BeginDeferWindowPos((int)placements.size());
    for (size_t index = 0; index < placements.size(); ++index) {
      const auto &p = placements[index];
      auto &applied = settingsLayout.applied[index];
      HWND control = SettingsControl(hwnd, p.id);
      if (!control)
        continue;
      int offset =
          Settings().animationLevel == AnimationLevel::Advanced
              ? (int)std::lround((1 - ItemEntrance(itemsProgress, p.group)) * 8)
              : 0;
      int top = p.y + offset;
      if (applied.control == control && applied.x == p.x &&
          applied.top == top && applied.width == p.w && applied.height == p.h)
        continue;
      bool fieldResized = applied.control != control || applied.width != p.w ||
                          applied.height != p.h;
      applied = {control, p.x, top, p.w, p.h};
      wchar_t type[24]{};
      GetClassNameW(control, type, 24);
      if (batch)
        batch = DeferWindowPos(batch, control, nullptr, p.x, top, p.w,
                               lstrcmpiW(type, L"ComboBox") == 0 ? 430 : p.h,
                               SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW |
                                   (fieldResized ? 0 : SWP_NOSIZE));
      moved.push_back(index);
    }
    if (!batch || !EndDeferWindowPos(batch))
      for (size_t index : moved) {
        const auto &p = placements[index];
        const auto &applied = settingsLayout.applied[index];
        wchar_t type[24]{};
        GetClassNameW(applied.control, type, 24);
        SetWindowPos(applied.control, nullptr, p.x, applied.top, p.w,
                     lstrcmpiW(type, L"ComboBox") == 0 ? 430 : p.h,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
      }
    if (!moved.empty())
      RedrawWindow(content, nullptr, nullptr,
                   RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE);
  }
  if (settingsLayout.scrollMaximum != maximum ||
      settingsLayout.scrollPage != bodyH ||
      settingsLayout.scrollPosition != Ui().settingsScrollY) {
    SCROLLINFO scroll{sizeof(scroll)};
    scroll.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    scroll.nMax = std::max(0, contentEnd + 15);
    scroll.nPage = bodyH;
    scroll.nPos = Ui().settingsScrollY;
    SetScrollInfo(hwnd, SB_VERT, &scroll, TRUE);
    settingsLayout.scrollMaximum = maximum;
    settingsLayout.scrollPage = bodyH;
    settingsLayout.scrollPosition = Ui().settingsScrollY;
  }
}
int WrappedHeight(HWND control, int width) {
  HDC dc = GetDC(control);
  if (!dc)
    return 28;
  HGDIOBJ old =
      SelectObject(dc, (HFONT)SendMessageW(control, WM_GETFONT, 0, 0));
  RECT measured{0, 0, std::max(40, width), 0};
  auto text = GetText(control);
  DrawTextW(dc, text.c_str(), -1, &measured,
            DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
  SelectObject(dc, old);
  ReleaseDC(control, dc);
  return std::max(MeasuredTextHeight(control), (int)measured.bottom);
}
} // namespace
void AdvanceSettingsScroll() {
  if (!Ui().settingsScrollStartMs)
    return;
  double t = (AnimationNowMs() - Ui().settingsScrollStartMs) / 200.0;
  if (Settings().animationLevel == AnimationLevel::Off ||
      !Settings().smoothScrollingEnabled)
    t = 1;
  Ui().settingsScrollCurrent =
      Ui().settingsScrollStart +
      (Ui().settingsScrollTarget - Ui().settingsScrollStart) *
          CubicBezierEase(t, .22, 1, .36, 1);
  Ui().settingsScrollY = (int)std::lround(Ui().settingsScrollCurrent);
  if (t >= 1)
    Ui().settingsScrollStartMs = 0;
}
void ScrollSettingsTo(HWND hwnd, int next, bool smooth) {
  SCROLLINFO info{sizeof(info)};
  info.fMask = SIF_ALL;
  GetScrollInfo(hwnd, SB_VERT, &info);
  next = std::clamp(next, 0, std::max(0, info.nMax - (int)info.nPage + 1));
  if (smooth && Ui().settingsScrollStartMs &&
      next == (int)Ui().settingsScrollTarget)
    return;
  AdvanceSettingsScroll();
  Ui().settingsScrollStart = Ui().settingsScrollCurrent;
  Ui().settingsScrollTarget = next;
  if (smooth && Settings().smoothScrollingEnabled &&
      Settings().animationLevel != AnimationLevel::Off) {
    Ui().settingsScrollStartMs = AnimationNowMs();
    RestartAnimation(hwnd, AnimChannel::SmoothScroll, 1, 200);
  } else {
    Ui().settingsScrollStartMs = 0;
    Ui().settingsScrollY = next;
    Ui().settingsScrollCurrent = next;
  }
  ResizeSettingsLayout(hwnd);
}
void SetSettingsSaveResult(bool saved) {
  Ui().settingsSaveFailed = !saved;
  HWND hwnd = Ui().settingsWindow;
  if (!hwnd || !SettingsControl(hwnd, IDC_SETTINGS_SAVE_STATUS))
    return;
  SetText(SettingsControl(hwnd, IDC_SETTINGS_SAVE_STATUS),
          saved ? L""
                : Tr(L"Settings not saved. Active for this session only.",
                     L"设置未保存，仅在本次运行生效。"));
  ShowWindow(SettingsControl(hwnd, IDC_SETTINGS_RETRY),
             saved ? SW_HIDE : SW_SHOW);
  ShowWindow(SettingsControl(hwnd, IDC_SETTINGS_SAVE_STATUS),
             saved ? SW_HIDE : SW_SHOW);
  ResizeSettingsLayout(hwnd);
}
void ResizeSettingsLayout(HWND hwnd) {
  if (!hwnd || Ui().settingsLayoutActive)
    return;
  Ui().settingsLayoutActive = true;
  RECT client{};
  GetClientRect(hwnd, &client);
  int width = std::max(1, (int)client.right),
      height = std::max(1, (int)client.bottom);
  if (settingsLayout.window == hwnd && settingsLayout.width == width &&
      settingsLayout.height == height && settingsLayout.font == Ui().font &&
      settingsLayout.language == Settings().language &&
      settingsLayout.scale == Settings().textScale &&
      settingsLayout.density == Settings().layoutDensity &&
      settingsLayout.failed == Ui().settingsSaveFailed &&
      GetPropW(hwnd, L"Attendance.LayoutReady")) {
    PositionSettingsContent(hwnd, settingsLayout.placements,
                            settingsLayout.contentEnd);
    Ui().settingsLayoutActive = false;
    return;
  }
  WorkSample layoutSample(true);
  RedrawScope redraw(hwnd);
  const int pad = 24, gap = 24;
  int resetWidth =
      MeasuredTextWidth(SettingsControl(hwnd, IDC_SETTINGS_RESET)) + 40;
  int closeWidth = std::max(
      100, MeasuredTextWidth(SettingsControl(hwnd, IDC_SETTINGS_CLOSE)) + 40);
  bool stacked = resetWidth + closeWidth + 12 > width - pad * 2;
  int buttonH = std::max(
      40, MeasuredTextHeight(SettingsControl(hwnd, IDC_SETTINGS_RESET)) + 16);
  int footerH = 24 + buttonH * (stacked ? 2 : 1) + (stacked ? 8 : 0) +
                (Ui().settingsSaveFailed ? 72 : 0);
  Ui().settingsBodyTop = std::max(
      72, MeasuredTextHeight(SettingsControl(hwnd, IDC_SETTINGS_TITLE)) + 40);
  Ui().settingsBodyBottom =
      std::max(Ui().settingsBodyTop + 1, height - footerH);
  int columns = width >= 800 ? 2 : 1,
      fieldWidth =
          std::max(1, (width - pad * 2 - gap * (columns - 1)) / columns);
  auto fixed = [&](int id, int x, int y, int w, int h) {
    HWND control = SettingsControl(hwnd, id);
    if (!control)
      return;
    SetWindowRgn(control, nullptr, FALSE);
    SetWindowPos(control, nullptr, x, y, std::max(1, w), std::max(1, h),
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
  };
  fixed(IDC_SETTINGS_TITLE, pad, 20, width - pad * 2,
        Ui().settingsBodyTop - 30);
  int actionY = height - 16 - buttonH * (stacked ? 2 : 1) - (stacked ? 8 : 0);
  fixed(IDC_SETTINGS_RESET, pad, actionY,
        stacked ? width - pad * 2
                : std::min(resetWidth, width - pad * 2 - closeWidth - 12),
        buttonH);
  fixed(IDC_SETTINGS_CLOSE, stacked ? pad : width - pad - closeWidth,
        stacked ? actionY + buttonH + 8 : actionY,
        stacked ? width - pad * 2 : closeWidth, buttonH);
  fixed(IDC_SETTINGS_SAVE_STATUS, pad, Ui().settingsBodyBottom + 8,
        std::max(40, width - pad * 2 - 100), 60);
  fixed(IDC_SETTINGS_RETRY, width - pad - 92, Ui().settingsBodyBottom + 12, 92,
        40);
  std::vector<SettingsPlacement> placements;
  const std::pair<int, int> fields[] = {
      {IDC_SETTINGS_LANG_LABEL, IDC_SETTINGS_LANGUAGE},
      {IDC_SETTINGS_FONT_LABEL, IDC_SETTINGS_FONT},
      {IDC_SETTINGS_THEME_LABEL, IDC_SETTINGS_THEME},
      {IDC_SETTINGS_ACCENT_LABEL, IDC_SETTINGS_ACCENT},
      {IDC_SETTINGS_TEXT_SCALE_LABEL, IDC_SETTINGS_TEXT_SCALE},
      {IDC_SETTINGS_DENSITY_LABEL, IDC_SETTINGS_DENSITY},
      {IDC_SETTINGS_ANIMATION_LABEL, IDC_SETTINGS_ANIMATION_LEVEL},
      {IDC_SETTINGS_PARTICLE_LABEL, IDC_SETTINGS_PARTICLE_LEVEL},
      {IDC_SETTINGS_REPORT_LABEL, IDC_SETTINGS_REPORT_TEMPLATE},
      {IDC_SETTINGS_AUTOSAVE_LABEL, IDC_SETTINGS_AUTOSAVE_INTERVAL},
      {IDC_SETTINGS_SCROLL_FPS_LABEL, IDC_SETTINGS_SCROLL_FPS}};
  int y = 8, group = 0;
  for (int row = 0; row < (int)std::size(fields); row += columns) {
    int labelH = 24;
    for (int col = 0; col < columns && row + col < (int)std::size(fields);
         ++col)
      labelH = std::max(
          labelH, WrappedHeight(SettingsControl(hwnd, fields[row + col].first),
                                fieldWidth));
    int valueH = std::max(40, ComboItemHeight() + 12);
    for (int col = 0; col < columns && row + col < (int)std::size(fields);
         ++col) {
      auto field = fields[row + col];
      int x = pad + col * (fieldWidth + gap);
      placements.push_back({field.first, x, y, fieldWidth, labelH, group});
      bool fps = field.second == IDC_SETTINGS_SCROLL_FPS;
      placements.push_back({field.second, x, y + labelH + 8,
                            fps ? 100 : fieldWidth, valueH, group});
      if (fps)
        placements.push_back({IDC_SETTINGS_SCROLL_FPS_UNIT, x + 112,
                              y + labelH + 8, 52, valueH, group});
      if (field.second == IDC_SETTINGS_FONT)
        placements.push_back({IDC_SETTINGS_FONT_LOADING, x,
                              y + labelH + valueH + 4, fieldWidth, 28, group});
    }
    y += labelH + valueH + 40;
    ++group;
  }
  const int toggles[] = {
      IDC_SETTINGS_PARTICLES,       IDC_SETTINGS_SMOOTH_SCROLL,
      IDC_SETTINGS_SHOW_STATS,      IDC_SETTINGS_SHOW_HINT,
      IDC_SETTINGS_TABLE_GRID,      IDC_SETTINGS_RISK_ALERTS,
      IDC_SETTINGS_AUTOSAVE_PROMPT, IDC_SETTINGS_COMMAND_PALETTE,
      IDC_SETTINGS_ADVANCED_FILTER};
  y += 8;
  for (int row = 0; row < (int)std::size(toggles); row += columns) {
    int rowH = Settings().layoutDensity == LayoutDensity::Compact ? 36 : 40;
    for (int col = 0; col < columns && row + col < (int)std::size(toggles);
         ++col)
      rowH = std::max(rowH,
                      WrappedHeight(SettingsControl(hwnd, toggles[row + col]),
                                    fieldWidth - 36) +
                          16);
    for (int col = 0; col < columns && row + col < (int)std::size(toggles);
         ++col)
      placements.push_back({toggles[row + col], pad + col * (fieldWidth + gap),
                            y, fieldWidth, rowH, group});
    y += rowH + 12;
    ++group;
  }
  settingsLayout.window = hwnd;
  settingsLayout.width = width;
  settingsLayout.height = height;
  settingsLayout.font = Ui().font;
  settingsLayout.language = Settings().language;
  settingsLayout.scale = Settings().textScale;
  settingsLayout.density = Settings().layoutDensity;
  settingsLayout.failed = Ui().settingsSaveFailed;
  settingsLayout.contentEnd = y;
  settingsLayout.placements = std::move(placements);
  settingsLayout.applied.clear();
  settingsLayout.viewportBounds = {};
  settingsLayout.contentWidth = settingsLayout.contentHeight = -1;
  settingsLayout.contentY = INT_MIN;
  settingsLayout.scrollMaximum = settingsLayout.scrollPage =
      settingsLayout.scrollPosition = -1;
  SetPropW(hwnd, L"Attendance.LayoutReady", (HANDLE)1);
  PositionSettingsContent(hwnd, settingsLayout.placements, y);
  Ui().settingsLayoutActive = false;
}
void EnsureSettingsControlVisible(HWND control) {
  HWND hwnd = Ui().settingsWindow;
  if (!hwnd || !control || !IsChild(hwnd, control))
    return;
  int id = GetDlgCtrlID(control);
  if (id == IDC_SETTINGS_CLOSE || id == IDC_SETTINGS_RESET ||
      id == IDC_SETTINGS_RETRY)
    return;
  RECT box{};
  GetWindowRect(control, &box);
  MapWindowPoints(nullptr, hwnd, (POINT *)&box, 2);
  int next = Ui().settingsScrollY;
  if (box.top < Ui().settingsBodyTop + 8)
    next += box.top - Ui().settingsBodyTop - 8;
  else if (box.bottom > Ui().settingsBodyBottom - 8)
    next += box.bottom - Ui().settingsBodyBottom + 8;
  if (next != Ui().settingsScrollY)
    ScrollSettingsTo(hwnd, next, false);
}

} // namespace attendance
