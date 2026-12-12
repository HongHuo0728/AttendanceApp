#pragma once
#include "core/types.h"
namespace attendance {
void FillSettingsCombos(HWND hwnd, bool refillLanguageAndFont = true);
void ApplySettingsLanguage(HWND hwnd);
int NormalizeScrollFrameRateInput(HWND hwnd);
void ApplySettingsFromWindow(HWND hwnd);
void ResizeSettingsLayout(HWND hwnd);
LRESULT CALLBACK SettingsProc(HWND hwnd, UINT msg, WPARAM wParam,
                              LPARAM lParam);
HWND EnsureSettingsWindowCreated();
void SyncSettingsWindowState(HWND hwnd);
void HideSettingsWindow();
LRESULT CreateSettingsFields(HWND hwnd);
void AdvanceSettingsScroll();
void ScrollSettingsTo(HWND,int,bool);

} // namespace attendance
