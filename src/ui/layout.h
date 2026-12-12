#pragma once

#include "core/types.h"

namespace attendance {

void ToggleFullscreen(HWND hwnd);
void ResizeLayout(HWND hwnd);
inline constexpr UINT_PTR LayoutTimer = 0x213;
void RequestMainResize(HWND window);
void FlushMainResize(HWND window);
void ReleaseMainLayout(HWND window);
void EnsureMainControlVisible(HWND control);
void ScrollMainWindow(HWND hwnd, int bar, int code, int wheelDelta = 0);

} // namespace attendance
