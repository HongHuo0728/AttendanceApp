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
void ApplyFontListToSettings(HWND hwnd) {
  if (!hwnd || !IsWindow(hwnd))
    return;
  HWND font = SettingsControl(hwnd, IDC_SETTINGS_FONT);
  if (!font)
    return;
  bool cacheReady = false;
  {
    std::lock_guard<std::mutex> lock(Fonts().fontEnumerationMutex);
    cacheReady = Fonts().fontCacheReady;
  }
  SetText(SettingsControl(hwnd, IDC_SETTINGS_FONT_LOADING),
          cacheReady ? L"" : Tr(L"Loading fonts...", L"正在加载字体…"));
  if (SendMessageW(font, CB_GETDROPPEDSTATE, 0, 0)) {
    Fonts().fontComboRefreshPending = true;
    return;
  }

  std::vector<std::wstring> fonts;
  uint64_t generation = 0;
  {
    std::lock_guard<std::mutex> lock(Fonts().fontEnumerationMutex);
    generation = Fonts().fontPublishedGeneration;
    if (generation == Fonts().fontAppliedGeneration &&
        SendMessageW(font, CB_GETCOUNT, 0, 0) > 0) {
      LRESULT selected =
          SendMessageW(font, CB_FINDSTRINGEXACT, static_cast<WPARAM>(-1),
                       reinterpret_cast<LPARAM>(Settings().fontFamily.c_str()));
      if (selected != CB_ERR) {
        SendMessageW(font, CB_SETCURSEL, selected, 0);
        Fonts().fontComboRefreshPending = false;
        return;
      }
    }
    if (Fonts().fontCacheReady)
      fonts = Fonts().availableFonts;
  }
  if (std::find(fonts.begin(), fonts.end(), Settings().fontFamily) ==
      fonts.end()) {
    fonts.push_back(Settings().fontFamily);
    std::sort(fonts.begin(), fonts.end());
  }

  RedrawScope redraw(font);
  SendMessageW(font, CB_RESETCONTENT, 0, 0);
  int selected = 0;
  for (int i = 0; i < static_cast<int>(fonts.size()); ++i) {
    SendMessageW(font, CB_ADDSTRING, 0,
                 reinterpret_cast<LPARAM>(fonts[i].c_str()));
    if (Settings().fontFamily == fonts[i])
      selected = i;
  }
  SendMessageW(font, CB_SETCURSEL, selected, 0);
  InvalidateRect(font, nullptr, FALSE);
  Fonts().fontComboRefreshPending = false;
  Fonts().fontAppliedGeneration = generation;
  bool ready = false;
  {
    std::lock_guard<std::mutex> lock(Fonts().fontEnumerationMutex);
    ready = Fonts().fontCacheReady;
  }
  SetText(SettingsControl(hwnd, IDC_SETTINGS_FONT_LOADING),
          ready ? L"" : Tr(L"Loading fonts...", L"正在加载字体…"));
}

void FillSettingsCombos(HWND hwnd, bool refillLanguageAndFont) {
  RedrawScope redraw(hwnd);
  HWND language = SettingsControl(hwnd, IDC_SETTINGS_LANGUAGE);
  HWND font = SettingsControl(hwnd, IDC_SETTINGS_FONT);
  HWND animation = SettingsControl(hwnd, IDC_SETTINGS_ANIMATION_LEVEL);
  HWND particle = SettingsControl(hwnd, IDC_SETTINGS_PARTICLE_LEVEL);
  HWND report = SettingsControl(hwnd, IDC_SETTINGS_REPORT_TEMPLATE);
  HWND theme = SettingsControl(hwnd, IDC_SETTINGS_THEME);
  HWND accent = SettingsControl(hwnd, IDC_SETTINGS_ACCENT);
  HWND textScale = SettingsControl(hwnd, IDC_SETTINGS_TEXT_SCALE);
  HWND density = SettingsControl(hwnd, IDC_SETTINGS_DENSITY);
  HWND autosave = SettingsControl(hwnd, IDC_SETTINGS_AUTOSAVE_INTERVAL);

  if (refillLanguageAndFont) {
    SendMessageW(language, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i <= (int)UiLanguage::ChineseTraditionalHongKong; ++i) {
      SendMessageW(language, CB_ADDSTRING, 0,
                   (LPARAM)LanguageName((UiLanguage)i));
    }
  }
  SendMessageW(language, CB_SETCURSEL, (WPARAM)Settings().language, 0);

  if (refillLanguageAndFont) {
    ApplyFontListToSettings(hwnd);
  }

  SendMessageW(animation, CB_RESETCONTENT, 0, 0);
  for (int i = 0; i <= 2; ++i) {
    std::wstring label = AnimationLevelName((AnimationLevel)i);
    SendMessageW(animation, CB_ADDSTRING, 0, (LPARAM)label.c_str());
  }
  SendMessageW(animation, CB_SETCURSEL, (WPARAM)Settings().animationLevel, 0);

  SendMessageW(particle, CB_RESETCONTENT, 0, 0);
  for (int i = 0; i <= 2; ++i) {
    std::wstring label = ParticleLevelName((ParticleLevel)i);
    SendMessageW(particle, CB_ADDSTRING, 0, (LPARAM)label.c_str());
  }
  SendMessageW(particle, CB_SETCURSEL, (WPARAM)Settings().particleLevel, 0);

  SendMessageW(report, CB_RESETCONTENT, 0, 0);
  for (int i = 0; i <= 3; ++i) {
    std::wstring label = ReportTemplateName((ReportTemplate)i);
    SendMessageW(report, CB_ADDSTRING, 0, (LPARAM)label.c_str());
  }
  SendMessageW(report, CB_SETCURSEL, (WPARAM)Settings().reportTemplate, 0);

  SendMessageW(theme, CB_RESETCONTENT, 0, 0);
  SendMessageW(theme, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"Pure black", L"\u7eaf\u9ed1").c_str());
  SendMessageW(theme, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"Pure white", L"\u7eaf\u767d").c_str());
  SendMessageW(theme, CB_SETCURSEL, (WPARAM)Settings().theme, 0);

  SendMessageW(accent, CB_RESETCONTENT, 0, 0);
  SendMessageW(accent, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"Neutral", L"\u4e2d\u6027\u7070").c_str());
  SendMessageW(
      accent, CB_ADDSTRING, 0,
      (LPARAM)Tr(L"Muted sage", L"\u4f4e\u9971\u548c\u9f20\u5c3e\u8349")
          .c_str());
  SendMessageW(
      accent, CB_ADDSTRING, 0,
      (LPARAM)Tr(L"Muted cyan", L"\u4f4e\u9971\u548c\u9752\u8272").c_str());
  SendMessageW(accent, CB_SETCURSEL, (WPARAM)Settings().accentTone, 0);

  SendMessageW(textScale, CB_RESETCONTENT, 0, 0);
  SendMessageW(textScale, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"Small", L"\u5c0f").c_str());
  SendMessageW(textScale, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"Standard", L"\u6807\u51c6").c_str());
  SendMessageW(textScale, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"Large", L"\u5927").c_str());
  SendMessageW(textScale, CB_SETCURSEL, (WPARAM)Settings().textScale, 0);

  SendMessageW(density, CB_RESETCONTENT, 0, 0);
  SendMessageW(density, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"Compact", L"\u7d27\u51d1").c_str());
  SendMessageW(density, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"Comfortable", L"\u8212\u9002").c_str());
  SendMessageW(density, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"Spacious", L"\u5bbd\u677e").c_str());
  SendMessageW(density, CB_SETCURSEL, (WPARAM)Settings().layoutDensity, 0);

  SendMessageW(autosave, CB_RESETCONTENT, 0, 0);
  SendMessageW(autosave, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"Off", L"\u5173\u95ed").c_str());
  SendMessageW(autosave, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"30 seconds", L"30 \u79d2").c_str());
  SendMessageW(autosave, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"1 minute", L"1 \u5206\u949f").c_str());
  SendMessageW(autosave, CB_ADDSTRING, 0,
               (LPARAM)Tr(L"5 minutes", L"5 \u5206\u949f").c_str());
  int autosaveIndex = Settings().autosaveIntervalSeconds == 0     ? 0
                      : Settings().autosaveIntervalSeconds == 60  ? 2
                      : Settings().autosaveIntervalSeconds == 300 ? 3
                                                                  : 1;
  SendMessageW(autosave, CB_SETCURSEL, autosaveIndex, 0);

  if (!Ui().languageUpdateActive) {
    const HWND combos[] = {language, font,   animation, particle, report,
                           theme,    accent, textScale, density,  autosave};
    for (HWND combo : combos) {
      RedrawWindow(combo, nullptr, nullptr, RDW_INVALIDATE | RDW_NOERASE);
    }
  }
  EnableWindow(particle, Settings().particlesEnabled ? TRUE : FALSE);
}

void ApplySettingsLanguage(HWND hwnd) {
  RedrawScope redraw(hwnd);
  std::wstring settingsTitle = Tr(L"Settings", L"\u8bbe\u7f6e");
  SetWindowTextW(hwnd, settingsTitle.c_str());
  SetText(SettingsControl(hwnd, IDC_SETTINGS_TITLE),
          Tr(L"Settings", L"\u8bbe\u7f6e"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_LANG_LABEL),
          Tr(L"Language", L"\u8bed\u8a00"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_FONT_LABEL),
          Tr(L"Interface Font", L"\u754c\u9762\u5b57\u4f53"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_ANIMATION_LABEL),
          Tr(L"Animation level", L"\u52a8\u753b\u5f3a\u5ea6"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_PARTICLE_LABEL),
          Tr(L"Particle density", L"\u7c92\u5b50\u5bc6\u5ea6"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_REPORT_LABEL),
          Tr(L"Report template", L"\u62a5\u544a\u6a21\u677f"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_PARTICLES),
          ParticleEffectsLabel());
  SetText(SettingsControl(hwnd, IDC_SETTINGS_RISK_ALERTS),
          Tr(L"Enable risk student reminders",
             L"\u542f\u7528\u98ce\u9669\u5b66\u751f\u63d0\u9192"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_AUTOSAVE_PROMPT),
          Tr(L"Prompt for autosave recovery",
             L"\u542f\u52a8\u65f6\u63d0\u793a\u6062\u590d\u81ea\u52a8\u4fdd"
             L"\u5b58"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_COMMAND_PALETTE),
          Tr(L"Enable Ctrl+K command palette",
             L"\u542f\u7528 Ctrl+K \u547d\u4ee4\u9762\u677f"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_ADVANCED_FILTER),
          Tr(L"Enable advanced filter syntax",
             L"\u542f\u7528\u9ad8\u7ea7\u7b5b\u9009\u8bed\u6cd5"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_SMOOTH_SCROLL),
          SmoothDropdownScrollingLabel());
  SetText(SettingsControl(hwnd, IDC_SETTINGS_THEME_LABEL),
          Tr(L"Theme", L"\u4e3b\u9898"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_ACCENT_LABEL),
          Tr(L"Accent tone", L"\u5f3a\u8c03\u8272\u8c03"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_TEXT_SCALE_LABEL),
          Tr(L"Text size", L"\u6587\u5b57\u5927\u5c0f"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_DENSITY_LABEL),
          Tr(L"Interface density", L"\u754c\u9762\u5bc6\u5ea6"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_AUTOSAVE_LABEL),
          Tr(L"Autosave interval", L"\u81ea\u52a8\u4fdd\u5b58\u95f4\u9694"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_SCROLL_FPS_LABEL),
          ScrollFrameRateLabel());
  SetText(SettingsControl(hwnd, IDC_SETTINGS_SCROLL_FPS_UNIT), L"FPS");
  SetText(SettingsControl(hwnd, IDC_SETTINGS_SCROLL_FPS),
          std::to_wstring(Settings().scrollAnimationFps.load()));
  ConfigureEditMetrics(SettingsControl(hwnd, IDC_SETTINGS_SCROLL_FPS));
  SetText(
      SettingsControl(hwnd, IDC_SETTINGS_SHOW_STATS),
      Tr(L"Show statistics cards", L"\u663e\u793a\u7edf\u8ba1\u5361\u7247"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_SHOW_HINT),
          Tr(L"Show bottom usage hint",
             L"\u663e\u793a\u5e95\u90e8\u4f7f\u7528\u63d0\u793a"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_TABLE_GRID),
          Tr(L"Show table grid lines",
             L"\u663e\u793a\u8868\u683c\u7f51\u683c\u7ebf"));

  SetText(SettingsControl(hwnd, IDC_SETTINGS_CLOSE),
          Tr(L"Close", L"\u5173\u95ed"));
  SetText(SettingsControl(hwnd, IDC_SETTINGS_RESET),
          Tr(L"Reset All Settings", L"\u91cd\u7f6e\u6240\u6709\u8bbe\u7f6e"));
  SetAccessibleName(SettingsControl(hwnd, IDC_SETTINGS_LANGUAGE),
                    Tr(L"Language", L"\u8bed\u8a00"));
  SetAccessibleName(SettingsControl(hwnd, IDC_SETTINGS_FONT),
                    Tr(L"Interface Font", L"\u754c\u9762\u5b57\u4f53"));
  SetAccessibleName(SettingsControl(hwnd, IDC_SETTINGS_ANIMATION_LEVEL),
                    Tr(L"Animation level", L"\u52a8\u753b\u5f3a\u5ea6"));
  SetAccessibleName(SettingsControl(hwnd, IDC_SETTINGS_PARTICLE_LEVEL),
                    Tr(L"Particle density", L"\u7c92\u5b50\u5bc6\u5ea6"));
  SetAccessibleName(SettingsControl(hwnd, IDC_SETTINGS_REPORT_TEMPLATE),
                    Tr(L"Report template", L"\u62a5\u544a\u6a21\u677f"));
  SetAccessibleName(SettingsControl(hwnd, IDC_SETTINGS_THEME),
                    Tr(L"Theme", L"\u4e3b\u9898"));
  SetAccessibleName(SettingsControl(hwnd, IDC_SETTINGS_ACCENT),
                    Tr(L"Accent tone", L"\u5f3a\u8c03\u8272\u8c03"));
  SetAccessibleName(SettingsControl(hwnd, IDC_SETTINGS_TEXT_SCALE),
                    Tr(L"Text size", L"\u6587\u5b57\u5927\u5c0f"));
  SetAccessibleName(SettingsControl(hwnd, IDC_SETTINGS_DENSITY),
                    Tr(L"Interface density", L"\u754c\u9762\u5bc6\u5ea6"));
  SetAccessibleName(
      SettingsControl(hwnd, IDC_SETTINGS_AUTOSAVE_INTERVAL),
      Tr(L"Autosave interval", L"\u81ea\u52a8\u4fdd\u5b58\u95f4\u9694"));
  SetAccessibleName(SettingsControl(hwnd, IDC_SETTINGS_SCROLL_FPS),
                    ScrollFrameRateLabel());
  for (const auto &binding : SettingToggleBindings()) {
    SendMessageW(SettingsControl(hwnd, binding.id), BM_SETCHECK,
                 *binding.value ? BST_CHECKED : BST_UNCHECKED, 0);
  }
  FillSettingsCombos(hwnd, !Ui().languageUpdateActive);
  SetText(SettingsControl(hwnd, IDC_SETTINGS_RETRY), Tr(L"Retry", L"重试"));
  SetSettingsSaveResult(!Ui().settingsSaveFailed);
}

void ApplyLanguageAtomically(HWND settingsWindow) {
  const HWND candidates[] = {Ui().hwnd, settingsWindow, Ui().chartWindow,
                             Ui().quickRollCallWindow};
  std::vector<HWND> roots;
  for (HWND root : candidates) {
    if (root && IsWindow(root) &&
        std::find(roots.begin(), roots.end(), root) == roots.end()) {
      roots.push_back(root);
    }
  }
  std::vector<HWND> redrawWindows = roots;
  for (HWND root : roots) {
    EnumChildWindows(
        root,
        [](HWND child, LPARAM data) -> BOOL {
          auto *windows = reinterpret_cast<std::vector<HWND> *>(data);
          if (std::find(windows->begin(), windows->end(), child) ==
              windows->end()) {
            windows->push_back(child);
          }
          return TRUE;
        },
        reinterpret_cast<LPARAM>(&redrawWindows));
  }
  HWND previousFocus = GetFocus();
  Ui().languageUpdateActive = true;
  std::vector<std::unique_ptr<RedrawScope>> redrawScopes;
  for (HWND window : redrawWindows)
    redrawScopes.push_back(std::make_unique<RedrawScope>(window));

  ApplyMainLanguage();
  RefreshCourseCombo();
  if (settingsWindow && IsWindow(settingsWindow))
    ApplySettingsLanguage(settingsWindow);
  if (Ui().chartWindow && IsWindow(Ui().chartWindow)) {
    SetWindowTextW(
        Ui().chartWindow,
        Tr(L"Statistics Chart", L"\u7edf\u8ba1\u56fe\u8868").c_str());
    SendMessageW(Ui().chartWindow, WM_SIZE, 0, 0);
  }
  if (Ui().quickRollCallWindow && IsWindow(Ui().quickRollCallWindow)) {
    SetWindowTextW(Ui().quickRollCallWindow,
                   Tr(L"Quick roll call", L"\u5feb\u901f\u70b9\u540d").c_str());
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_TITLE),
            Tr(L"Quick roll call", L"\u5feb\u901f\u70b9\u540d"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_NOTES_LABEL),
            Tr(L"Notes:", L"\u5907\u6ce8\uff1a"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_PRESENT),
            Tr(L"Present", L"\u51fa\u5e2d"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_ABSENT),
            Tr(L"Absent", L"\u7f3a\u5e2d"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_LATE),
            Tr(L"Late", L"\u8fdf\u5230"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_OTHER),
            Tr(L"Other", L"\u5176\u4ed6"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_PREVIOUS),
            Tr(L"Previous", L"\u4e0a\u4e00\u4f4d"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_SKIP),
            Tr(L"Skip", L"\u8df3\u8fc7"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_FINISH),
            Tr(L"Finish", L"\u5b8c\u6210"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_CANCEL),
            Tr(L"Cancel", L"\u53d6\u6d88"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_LEAVE),
            Tr(L"Leave", L"请假"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_PENDING),
            Tr(L"Pending", L"未点名"));
    SetText(SettingsControl(Ui().quickRollCallWindow, IDC_QUICK_HINT),
            Tr(L"Keys 1-6: Present, Absent, Late, Other, Leave, Pending; "
               L"arrows: Previous / Skip",
               L"数字键1至6选择六种状态，方向键上一位或跳过"));
    RefreshQuickRollCallWindow(Ui().quickRollCallWindow);
  }

  if (Ui().hwnd)
    ResizeLayout(Ui().hwnd);
  Ui().languageUpdateActive = false;
  redrawScopes.clear();
  if (settingsWindow)
    ResizeSettingsLayout(settingsWindow);
  if (previousFocus && IsWindow(previousFocus))
    SetFocus(previousFocus);
}

int NormalizeScrollFrameRateInput(HWND hwnd) {
  HWND edit = SettingsControl(hwnd, IDC_SETTINGS_SCROLL_FPS);
  int current = std::clamp(Settings().scrollAnimationFps.load(), 60, 360);
  int normalized = current;
  std::wstring value = TrimWide(GetText(edit));
  if (!value.empty()) {
    try {
      size_t parsed = 0;
      long long candidate = std::stoll(value, &parsed, 10);
      if (parsed == value.size()) {
        normalized = (int)std::clamp<long long>(candidate, 60, 360);
      }
    } catch (const std::exception &) {
      normalized = current;
    }
  }
  SetText(edit, std::to_wstring(normalized));
  ConfigureEditMetrics(edit);
  if (normalized != current) {
    Settings().scrollAnimationFps.store(normalized);
    SignalAnimationScheduler();
  }
  return normalized;
}

void ApplySettingsFromWindow(HWND hwnd) {
  const auto previousLanguage = Settings().language;
  const auto previousFont = Settings().fontFamily;
  const auto previousScale = Settings().textScale;
  const auto previousDensity = Settings().layoutDensity;
  const int previousAutosaveInterval = Settings().autosaveIntervalSeconds;
  UiTheme previousTheme = Settings().theme;
  AccentTone previousAccent = Settings().accentTone;
  UiTheme requestedTheme = Settings().theme;
  int language = (int)SendMessageW(SettingsControl(hwnd, IDC_SETTINGS_LANGUAGE),
                                   CB_GETCURSEL, 0, 0);
  int fontIndex = (int)SendMessageW(SettingsControl(hwnd, IDC_SETTINGS_FONT),
                                    CB_GETCURSEL, 0, 0);
  int animationIndex = (int)SendMessageW(
      SettingsControl(hwnd, IDC_SETTINGS_ANIMATION_LEVEL), CB_GETCURSEL, 0, 0);
  int particleIndex = (int)SendMessageW(
      SettingsControl(hwnd, IDC_SETTINGS_PARTICLE_LEVEL), CB_GETCURSEL, 0, 0);
  int reportIndex = (int)SendMessageW(
      SettingsControl(hwnd, IDC_SETTINGS_REPORT_TEMPLATE), CB_GETCURSEL, 0, 0);
  int themeIndex = (int)SendMessageW(SettingsControl(hwnd, IDC_SETTINGS_THEME),
                                     CB_GETCURSEL, 0, 0);
  int accentIndex = (int)SendMessageW(
      SettingsControl(hwnd, IDC_SETTINGS_ACCENT), CB_GETCURSEL, 0, 0);
  int textScaleIndex = (int)SendMessageW(
      SettingsControl(hwnd, IDC_SETTINGS_TEXT_SCALE), CB_GETCURSEL, 0, 0);
  int densityIndex = (int)SendMessageW(
      SettingsControl(hwnd, IDC_SETTINGS_DENSITY), CB_GETCURSEL, 0, 0);
  int autosaveIndex =
      (int)SendMessageW(SettingsControl(hwnd, IDC_SETTINGS_AUTOSAVE_INTERVAL),
                        CB_GETCURSEL, 0, 0);

  if (language < 0 || language > (int)UiLanguage::ChineseTraditionalHongKong)
    language = 0;
  Settings().language = (UiLanguage)language;
  if (animationIndex >= 0 && animationIndex <= 2)
    Settings().animationLevel = (AnimationLevel)animationIndex;
  if (particleIndex >= 0 && particleIndex <= 2)
    Settings().particleLevel = (ParticleLevel)particleIndex;
  if (reportIndex >= 0 && reportIndex <= 3)
    Settings().reportTemplate = (ReportTemplate)reportIndex;
  {
    if (themeIndex >= 0 && themeIndex <= 1)
      requestedTheme = (UiTheme)themeIndex;
    if (accentIndex >= 0 && accentIndex <= 2)
      Settings().accentTone = (AccentTone)accentIndex;
    if (textScaleIndex >= 0 && textScaleIndex <= 2)
      Settings().textScale = (TextScale)textScaleIndex;
    if (densityIndex >= 0 && densityIndex <= 2)
      Settings().layoutDensity = (LayoutDensity)densityIndex;
    static const int autosaveSeconds[] = {0, 30, 60, 300};
    if (autosaveIndex >= 0 && autosaveIndex <= 3)
      Settings().autosaveIntervalSeconds = autosaveSeconds[autosaveIndex];
    NormalizeScrollFrameRateInput(hwnd);
  }

  if (fontIndex >= 0) {
    std::wstring fontName =
        GetComboSelectedText(SettingsControl(hwnd, IDC_SETTINGS_FONT));
    if (!fontName.empty())
      Settings().fontFamily = fontName;
  }
  bool paletteChanged = requestedTheme != previousTheme ||
                        Settings().accentTone != previousAccent;
  if (paletteChanged) {
    BeginThemeTransition(requestedTheme);
  }
  if (paletteChanged || previousFont != Settings().fontFamily ||
      previousScale != Settings().textScale ||
      previousDensity != Settings().layoutDensity ||
      previousAutosaveInterval != Settings().autosaveIntervalSeconds) {
    // A palette transition changes colors only; it must not rebuild controls or
    // layout.
    if (previousFont != Settings().fontFamily ||
        previousScale != Settings().textScale ||
        previousDensity != Settings().layoutDensity) {
      ApplyVisualSettings(Ui().themeTransition.active);
      ResizeSettingsLayout(hwnd);
    }
    if (previousAutosaveInterval != Settings().autosaveIntervalSeconds &&
        Ui().hwnd) {
      KillTimer(Ui().hwnd, 1);
      if (Settings().autosaveIntervalSeconds > 0)
        SetTimer(Ui().hwnd, 1, Settings().autosaveIntervalSeconds * 1000,
                 nullptr);
    }
  }
  if (previousLanguage != Settings().language)
    ApplyLanguageAtomically(hwnd);
  if (Settings().animationLevel == AnimationLevel::Off) {
    SettleAllAnimations();
    Ui().settingsScrollStartMs = 0;
    Ui().settingsScrollY = (int)Ui().settingsScrollTarget;
    Ui().settingsScrollCurrent = Ui().settingsScrollTarget;
    RemoveAnimationState(hwnd);
    ApplyWindowOpacity(hwnd, 255);
    ResizeSettingsLayout(hwnd);
  }
  SaveSettingsWithFeedback(hwnd);
}


} // namespace attendance
