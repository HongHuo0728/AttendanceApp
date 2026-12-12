#pragma once
#include "core/types.h"
namespace attendance {
int ThemedMenuItemTop(const ThemedMenuState *state, int index);
int ThemedMenuTotalHeight(const ThemedMenuState *state);
int ThemedMenuContentTop(const ThemedMenuState *state);
int ThemedMenuContentBottom(const ThemedMenuState *state);
int FirstMenuRowAt(const ThemedMenuState*,int);
int ThemedMenuHitTest(ThemedMenuState *state, int y);
void ScrollThemedMenu(HWND hwnd, ThemedMenuState *state, int delta);
void QueueThemedMenuSmoothScroll(HWND hwnd, ThemedMenuState *state,
                                 int wheelDelta);
void UpdateThemedMenuSmoothScroll(HWND hwnd, ThemedMenuState *state);
int FindThemedMenuItem(const ThemedMenuState *state, int start, int direction);
int FirstThemedMenuItem(const ThemedMenuState *state);
int LastThemedMenuItem(const ThemedMenuState *state);
void EnsureThemedMenuItemVisible(HWND hwnd, ThemedMenuState *state, int index);
void SelectThemedMenuItem(HWND hwnd, ThemedMenuState *state, int index);
RECT ThemedMenuItemRect(HWND hwnd, const ThemedMenuState *state, int index);
void ApplyThemedMenuReveal(HWND hwnd, ThemedMenuState *state);
void PaintThemedPopupMenuContent(HWND hwnd, HDC hdc, ThemedMenuState *state);
void ReleaseThemedMenuBuffer(ThemedMenuState *state);
bool EnsureThemedMenuBuffer(HDC target, ThemedMenuState *state, int width,
                            int height);
void PaintThemedPopupMenu(HWND hwnd, HDC hdc, ThemedMenuState *state);
void CloseThemedPopupMenu(HWND hwnd, ThemedMenuState *state, int selected);
LRESULT CALLBACK ThemedMenuProc(HWND hwnd, UINT msg, WPARAM wParam,
                                LPARAM lParam);
void RegisterThemedMenuClass();
int MeasureThemedMenuWidth(const std::vector<ThemedMenuItem> &items);
int MenuRowHeight(const ThemedMenuState*,int);
RECT ThemedMenuScrollThumb(const ThemedMenuState*);
int UpdateThemedMenuTypeAhead(ThemedMenuState&,wchar_t,uint64_t);

} // namespace attendance
