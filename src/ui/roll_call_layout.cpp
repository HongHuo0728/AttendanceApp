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
void ResizeQuickRollCallLayout(HWND hwnd) {
  auto *state = reinterpret_cast<QuickRollCallState *>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!state || state->layoutActive)
    return;
  RECT rc{};
  GetClientRect(hwnd, &rc);
  int width = rc.right - rc.left;
  int height = rc.bottom - rc.top;
  if (width <= 0 || height <= 0)
    return;

  state->layoutActive = true;
  int pad = 28, innerW = std::max(1, width - pad * 2), gap = 12;
  struct Placement {
    int id, x, y, w, h;
  };
  std::vector<Placement> placements;
  auto move = [&](int id, int x, int y, int w, int h) {
    placements.push_back({id, x, y, std::max(1, w), std::max(1, h)});
  };
  auto block = [&](int id, int minimum, int textWidth) {
    return std::max(minimum,
                    WrappedTextHeight(GetDlgItem(hwnd, id), textWidth) + 4);
  };
  int y = 20, titleH = block(IDC_QUICK_TITLE, 38, innerW);
  move(IDC_QUICK_TITLE, pad, y, innerW, titleH);
  y += titleH + 12;
  int progressW = std::min(
      innerW / 2,
      std::max(220,
               MeasuredTextWidth(GetDlgItem(hwnd, IDC_QUICK_PROGRESS)) / 2 +
                   24));
  int metaW = std::max(1, innerW - progressW - gap);
  int courseH = block(IDC_QUICK_COURSE, 26, metaW),
      lessonH = block(IDC_QUICK_LESSON, 26, metaW);
  int progressH = block(IDC_QUICK_PROGRESS, 54, progressW);
  move(IDC_QUICK_COURSE, pad, y, metaW, courseH);
  move(IDC_QUICK_LESSON, pad, y + courseH + 4, metaW, lessonH);
  move(IDC_QUICK_PROGRESS, pad + metaW + gap, y, progressW, progressH);
  y += std::max(courseH + 4 + lessonH, progressH) + 20;
  int studentH = block(IDC_QUICK_STUDENT, 54, innerW);
  move(IDC_QUICK_STUDENT, pad, y, innerW, studentH);
  y += studentH + 8;
  int statusH = block(IDC_QUICK_STATUS, 30, innerW);
  move(IDC_QUICK_STATUS, pad, y, innerW, statusH);
  y += statusH + 20;
  int notesLabelH = block(IDC_QUICK_NOTES_LABEL, 24, innerW);
  move(IDC_QUICK_NOTES_LABEL, pad, y, innerW, notesLabelH);
  y += notesLabelH + 8;
  int notesH =
      std::max(44, MeasuredTextHeight(GetDlgItem(hwnd, IDC_QUICK_NOTES)) + 20);
  move(IDC_QUICK_NOTES, pad, y, innerW, notesH);
  y += notesH + 20;
  auto buttons = [&](const std::vector<int> &ids, int columns, int minH) {
    int cellW = (innerW - gap * (columns - 1)) / columns;
    for (size_t first = 0; first < ids.size(); first += columns) {
      int rowH = minH;
      for (int col = 0; col < columns && first + col < ids.size(); ++col)
        rowH =
            std::max(rowH, WrappedTextHeight(GetDlgItem(hwnd, ids[first + col]),
                                             cellW - 24) +
                               16);
      for (int col = 0; col < columns && first + col < ids.size(); ++col)
        move(ids[first + col], pad + col * (cellW + gap), y, cellW, rowH);
      y += rowH + gap;
    }
  };
  buttons({IDC_QUICK_PRESENT, IDC_QUICK_ABSENT, IDC_QUICK_LATE, IDC_QUICK_OTHER,
           IDC_QUICK_LEAVE, IDC_QUICK_PENDING},
          innerW >= 760 ? 6 : 3, 48);
  y += 8;
  buttons(
      {IDC_QUICK_PREVIOUS, IDC_QUICK_SKIP, IDC_QUICK_FINISH, IDC_QUICK_CANCEL},
      innerW >= 560 ? 4 : 2, 40);
  int hintH = block(IDC_QUICK_HINT, 28, innerW);
  move(IDC_QUICK_HINT, pad, y, innerW, hintH);
  y += hintH + pad;
  state->contentHeight = y;
  state->scrollY = std::clamp(state->scrollY, 0, std::max(0, y - height));
  RedrawScope redraw(hwnd);
  SCROLLINFO info{sizeof(info)};
  info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
  info.nMax = y - 1;
  info.nPage = height;
  info.nPos = state->scrollY;
  SetScrollInfo(hwnd, SB_VERT, &info, TRUE);
  RECT actualClient{};
  GetClientRect(hwnd, &actualClient);
  if (actualClient.right != width) {
    state->layoutActive = false;
    ResizeQuickRollCallLayout(hwnd);
    return;
  }
  HDWP defer = BeginDeferWindowPos((int)placements.size());
  for (const auto &p : placements)
    if (defer)
      defer = DeferWindowPos(defer, GetDlgItem(hwnd, p.id), nullptr, p.x,
                             p.y - state->scrollY, p.w, p.h,
                             SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
  if (defer)
    EndDeferWindowPos(defer);
  else
    for (const auto &p : placements)
      MoveWindow(GetDlgItem(hwnd, p.id), p.x, p.y - state->scrollY, p.w, p.h,
                 FALSE);
  state->layoutActive = false;
  RedrawWindow(hwnd, nullptr, nullptr,
               RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE);
}

void EnsureQuickRollCallControlVisible(HWND control) {
  HWND hwnd = Ui().quickRollCallWindow;
  if (!hwnd || GetParent(control) != hwnd)
    return;
  auto *state = reinterpret_cast<QuickRollCallState *>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!state || state->layoutActive)
    return;
  RECT box{}, client{};
  GetWindowRect(control, &box);
  MapWindowPoints(nullptr, hwnd, (POINT *)&box, 2);
  GetClientRect(hwnd, &client);
  int next = state->scrollY;
  if (box.top < 8)
    next += box.top - 8;
  else if (box.bottom > client.bottom - 8)
    next += box.bottom - client.bottom + 8;
  if (next != state->scrollY) {
    state->scrollY = next;
    ResizeQuickRollCallLayout(hwnd);
  }
}


} // namespace attendance
