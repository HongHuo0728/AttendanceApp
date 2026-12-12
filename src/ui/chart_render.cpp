#include "ui/gdi.h"
#include "ui/statistics.h"
#include "animation/scheduler.h"
#include "core/constants.h"
#include "core/status.h"
#include "localization/strings.h"
#include "model/query.h"
#include "model/state.h"
#include "settings/state.h"
#include "ui/motion.h"
#include "ui/redraw.h"
#include "ui/state.h"
#include "ui/title_bar.h"

namespace attendance {
namespace {
std::wstring ChartTitle() {
  auto title = Tr(L"Statistics Chart", L"统计图表");
  if (!Document().sheets.empty())
    title += L" - " + Document().sheets[Document().activeSheet].name;
  return title;
}
}
StatsChartLayout MeasureStatsChartLayout(HWND hwnd, int width) {
  StatsChartLayout layout;
  int pad = 24, inner = std::max(1, width - pad * 2);
  HDC dc = GetDC(hwnd);
  HGDIOBJ old = SelectObject(dc, Ui().titleFont);
  layout.title = {pad, 20, pad + inner, 20};
  auto title = ChartTitle();
  DrawTextW(dc, title.c_str(), -1, &layout.title,
            DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
  SelectObject(dc, Ui().font);
  int labelW = 0;
  for (auto key : StatusKeys) {
    auto text = StatusDisplayText(key);
    SIZE size{};
    GetTextExtentPoint32W(dc, text.c_str(), (int)text.size(), &size);
    labelW = std::max(labelW, (int)size.cx + 8);
  }
  labelW = std::clamp(labelW, 72, std::max(72, inner / 3));
  auto stats = CountRecords(Document().Records());
  int values[] = {stats.present, stats.absent, stats.late,
                  stats.other,   stats.leave,  stats.pending},
      countW = 32;
  for (int value : values) {
    auto text = std::to_wstring(value);
    SIZE size{};
    GetTextExtentPoint32W(dc, text.c_str(), (int)text.size(), &size);
    countW = std::max(countW, (int)size.cx + 8);
  }
  int barX = pad + labelW + 16,
      barRight = std::max(barX + 1, width - pad - countW - 16),
      y = layout.title.bottom + 24;
  for (size_t i = 0; i < StatusKeys.size(); ++i) {
    auto text = StatusDisplayText(StatusKeys[i]);
    RECT measured{0, 0, labelW, 0};
    DrawTextW(dc, text.c_str(), -1, &measured,
              DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    int rowH = std::max(36, (int)measured.bottom + 8);
    layout.labels[i] = {pad, y, pad + labelW, y + rowH};
    layout.bars[i] = {barX, y, barRight, y + rowH};
    layout.counts[i] = {barRight + 16, y, width - pad, y + rowH};
    y += rowH + 16;
  }
  layout.contentHeight = y + 8;
  SelectObject(dc, old);
  ReleaseDC(hwnd, dc);
  return layout;
}

void PaintStatsChart(HWND hwnd, HDC hdc) {
  RECT rc{};
  GetClientRect(hwnd, &rc);
  FillRect(hdc, &rc, Ui().bgBrush);

  auto stats = CountRecords(Document().Records());
  int values[] = {stats.present, stats.absent, stats.late,
                  stats.other,   stats.leave,  stats.pending};
  COLORREF colors[] = {RGB(126, 154, 142), RGB(170, 112, 112),
                       RGB(164, 146, 104), RGB(126, 126, 126),
                       RGB(110, 140, 180), RGB(100, 100, 120)};
  int maxValue =
      std::max(1, *std::max_element(std::begin(values), std::end(values)));
  double reveal = GetAnimationValue(hwnd, AnimChannel::Reveal, 1.0);

  SetBkMode(hdc, TRANSPARENT);
  SetTextColor(hdc, Ui().COLOR_TEXT);
  auto layout = MeasureStatsChartLayout(hwnd, rc.right);
  auto title = ChartTitle();
  RECT titleRect = layout.title;
  OffsetRect(&titleRect, 0, -Ui().chartScrollY);
  HGDIOBJ oldFont = SelectObject(hdc, Ui().titleFont);
  DrawTextW(hdc, title.c_str(), -1, &titleRect, DT_WORDBREAK | DT_NOPREFIX);

  SelectObject(hdc, Ui().font);
  for (int i = 0; i < 6; ++i) {
    std::wstring label = StatusDisplayText(StatusKeys[i]);
    RECT labelRect = layout.labels[i];
    OffsetRect(&labelRect, 0, -Ui().chartScrollY);
    DrawTextW(hdc, label.c_str(), -1, &labelRect,
              DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
    RECT barBg = layout.bars[i];
    OffsetRect(&barBg, 0, -Ui().chartScrollY);
    int barMaxW = barBg.right - barBg.left;
    HBRUSH bg = CreateSolidBrush(Ui().COLOR_PANEL);
    FillRect(hdc, &barBg, bg);
    DeleteObject(bg);

    double rowProgress = ItemEntrance(reveal, i);
    int width = (int)(barMaxW * (values[i] / (double)maxValue) * rowProgress);
    RECT bar = barBg;
    bar.right = bar.left + width;
    HBRUSH fill = CreateSolidBrush(colors[i]);
    FillRect(hdc, &bar, fill);
    DeleteObject(fill);

    std::wstring count = std::to_wstring(values[i]);
    RECT countRect = layout.counts[i];
    OffsetRect(&countRect, 0, -Ui().chartScrollY);
    DrawStableDigits(hdc, count, countRect, DT_RIGHT);
  }
  SelectObject(hdc, oldFont);
}


} // namespace attendance
