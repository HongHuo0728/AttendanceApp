#pragma once

#include "core/types.h"

namespace attendance {

void ApplyWindowAppearance(HWND hwnd);
void RefreshOpenAppTitleBars();
void ApplyWindowOpacity(HWND window, BYTE alpha);
void CenterOwnedWindow(HWND window, HWND owner);

} // namespace attendance
