#include "ui/roll_call_internal.h"
#include "ui/roll_call.h"
#include "animation/scheduler.h"
#include "app/validation.h"
#include "core/constants.h"
#include "core/status.h"
#include "core/text.h"
#include "localization/strings.h"
#include "model/history.h"
#include "model/state.h"
#include "model/workbook.h"
#include "ui/common.h"
#include "ui/controls.h"
#include "ui/dialogs.h"
#include "ui/drawing.h"
#include "ui/motion.h"
#include "ui/redraw.h"
#include "ui/state.h"
#include "ui/table.h"
#include "ui/theme.h"
#include "ui/title_bar.h"

namespace attendance {
void RefreshQuickRollCallWindow(HWND hwnd) {
  auto *state = reinterpret_cast<QuickRollCallState *>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!state || state->students.empty())
    return;
  state->index = std::min(state->index, state->students.size() - 1);

  const std::wstring &student = state->students[state->index];
  int recordIndex = FindQuickRollCallRecord(*state, student);
  std::wstring status;
  std::wstring notes;
  if (recordIndex >= 0) {
    status = state->workingRecords[recordIndex].status;
    notes = state->workingRecords[recordIndex].other;
  }

  size_t reviewed =
      (size_t)std::count(state->reviewed.begin(), state->reviewed.end(), true);
  size_t remaining = state->reviewed.size() - reviewed;
  std::wstringstream progress;
  progress << Tr(L"Reviewed", L"已检查") << L" " << reviewed << L" / "
           << state->students.size() << L"\n"
           << Tr(L"Remaining", L"剩余") << L" " << remaining;

  SetText(GetDlgItem(hwnd, IDC_QUICK_COURSE),
          Tr(L"Course:", L"课程：") + L" " + state->course);
  SetText(GetDlgItem(hwnd, IDC_QUICK_LESSON),
          Tr(L"Lesson:", L"课次：") + L" " + state->lesson);
  SetText(GetDlgItem(hwnd, IDC_QUICK_PROGRESS), progress.str());
  SetText(GetDlgItem(hwnd, IDC_QUICK_STUDENT), student);
  SetText(GetDlgItem(hwnd, IDC_QUICK_STATUS),
          Tr(L"Current status:", L"当前状态：") + L" " +
              LocalizedQuickRollCallStatus(status));
  SetText(GetDlgItem(hwnd, IDC_QUICK_NOTES), notes);
  SendMessageW(GetDlgItem(hwnd, IDC_QUICK_NOTES), EM_SETSEL, 0, 0);
  ResizeQuickRollCallLayout(hwnd);
  InvalidateRect(hwnd, nullptr, FALSE);
}

bool ApplyQuickRollCallStatus(HWND hwnd, const std::wstring &status) {
  auto *state = reinterpret_cast<QuickRollCallState *>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!state || state->students.empty())
    return false;

  std::wstring notes = TrimWide(GetText(GetDlgItem(hwnd, IDC_QUICK_NOTES)));
  if (!ValidStatusNote(status, notes)) {
    ThemedMessageBox(hwnd,
                     Tr(L"A note is required for Other and Leave.",
                        L"其他和请假必须填写备注。"),
                     Tr(L"Quick roll call", L"快速点名"), false);
    SetFocus(GetDlgItem(hwnd, IDC_QUICK_NOTES));
    return false;
  }
  if (!ValidateInputField(state->lesson, MAX_RECORD_FIELD_BYTES) ||
      !ValidateInputField(notes, MAX_RECORD_FIELD_BYTES))
    return false;

  const std::wstring &student = state->students[state->index];
  int recordIndex = FindQuickRollCallRecord(*state, student);
  if (recordIndex == -2) {
    ThemedMessageBox(
        hwnd,
        Tr(L"Duplicate lesson records must be resolved before quick roll call.",
           L"开始快速点名前必须先处理重复课次记录。"),
        Tr(L"Quick roll call", L"快速点名"), false);
    return false;
  }

  if (recordIndex < 0) {
    const size_t pendingAdds =
        state->workingRecords.size() >= Document().Records().size()
            ? state->workingRecords.size() - Document().Records().size() + 1
            : 1;
    if (!CanAppendRecords(pendingAdds))
      return false;
    state->workingRecords.push_back({state->lesson, student, status, notes});
    state->recordByStudent[student] =
        static_cast<int>(state->workingRecords.size() - 1);
    state->changed = true;
  } else {
    auto &record = state->workingRecords[recordIndex];
    if (record.status != status || record.other != notes) {
      record.status = status;
      record.other = notes;
      state->changed = true;
    }
  }
  state->reviewed[state->index] = true;
  if (state->index + 1 < state->students.size())
    ++state->index;
  RefreshQuickRollCallWindow(hwnd);
  return true;
}

void SkipQuickRollCallStudent(HWND hwnd) {
  auto *state = reinterpret_cast<QuickRollCallState *>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!state || state->students.empty())
    return;
  state->reviewed[state->index] = true;
  if (state->index + 1 < state->students.size())
    ++state->index;
  RefreshQuickRollCallWindow(hwnd);
}

void PreviousQuickRollCallStudent(HWND hwnd) {
  auto *state = reinterpret_cast<QuickRollCallState *>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!state || state->students.empty())
    return;
  if (state->index > 0)
    --state->index;
  RefreshQuickRollCallWindow(hwnd);
}

void CancelQuickRollCall(HWND hwnd) {
  auto *state = reinterpret_cast<QuickRollCallState *>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!state)
    return;
  if (state->changed && !state->allowClose) {
    int result = ThemedMessageBox(
        hwnd,
        Tr(L"Discard quick roll call changes?", L"放弃本次快速点名的修改吗？"),
        Tr(L"Quick roll call", L"快速点名"), true);
    if (result != IDYES)
      return;
  }
  state->allowClose = true;
  DestroyWindow(hwnd);
}

void FinishQuickRollCall(HWND hwnd) {
  auto *state = reinterpret_cast<QuickRollCallState *>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!state)
    return;
  size_t unreviewed = 0;
  for (size_t i = 0; i < state->students.size(); ++i) {
    int row = FindQuickRollCallRecord(*state, state->students[i]);
    if (!state->reviewed[i] || row < 0 ||
        state->workingRecords[row].status == L"Pending")
      ++unreviewed;
  }
  if (unreviewed > 0) {
    std::wstringstream warning;
    warning
        << unreviewed << L" "
        << Tr(L"Students remain unreviewed or Pending. Keep partial results?",
              L"仍有学生未检查或未点名，是否保留部分结果？");
    if (ThemedMessageBox(hwnd, warning.str(),
                         Tr(L"Quick roll call", L"快速点名"), true) != IDYES)
      return;
  }

  bool changed = state->changed;
  if (changed) {
    auto next = Document().sheets;
    next[Document().activeSheet].records = state->workingRecords;
    if (!CommitWorkbookInput(std::move(next))) return;
    SyncActiveSheet();
    RefreshList();
  }
  state->allowClose = true;
  DestroyWindow(hwnd);
  if (changed) {
    ShowMessage(
        Tr(L"Quick roll call changes were applied.", L"快速点名修改已应用。"),
        Tr(L"Quick roll call", L"快速点名"));
  }
}


} // namespace attendance
