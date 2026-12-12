#pragma once
#include "core/types.h"
namespace attendance {
int FindQuickRollCallRecord(const QuickRollCallState &state,
                            const std::wstring &student);
std::wstring LocalizedQuickRollCallStatus(const std::wstring &status);
void ResizeQuickRollCallLayout(HWND hwnd);
bool ApplyQuickRollCallStatus(HWND hwnd, const std::wstring &status);
void SkipQuickRollCallStudent(HWND hwnd);
void PreviousQuickRollCallStudent(HWND hwnd);
void CancelQuickRollCall(HWND hwnd);
void FinishQuickRollCall(HWND hwnd);
LRESULT CALLBACK QuickRollCallProc(HWND hwnd, UINT msg, WPARAM wParam,
                                   LPARAM lParam);

} // namespace attendance
