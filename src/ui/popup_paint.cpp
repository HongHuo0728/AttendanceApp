#include "animation/scheduler.h"
#include "core/constants.h"
#include "settings/state.h"
#include "ui/drawing.h"
#include "ui/layout.h"
#include "ui/motion.h"
#include "ui/popup_internal.h"
#include "ui/popup_menu.h"
#include "ui/state.h"

namespace attendance {
void PaintThemedPopupMenuContent(HWND hwnd, HDC hdc, ThemedMenuState *state) {
  RECT rc{};
  GetClientRect(hwnd, &rc);
  double reveal = GetAnimationValue(hwnd, AnimChannel::Reveal, 1.0);
  COLORREF fill = BlendColor(Ui().COLOR_BG, Ui().COLOR_ROW_ALT, reveal);
  COLORREF border = BlendColor(Ui().COLOR_PANEL, Ui().COLOR_BORDER, reveal);
  COLORREF hover = Ui().COLOR_HOVER;
  HBRUSH dcBrush = (HBRUSH)GetStockObject(DC_BRUSH);
  SetDCBrushColor(hdc, Ui().COLOR_BG);
  FillRect(hdc, &rc, dcBrush);
  PaintSurface(hdc, rc, fill);

  HGDIOBJ oldFont = SelectObject(hdc, Ui().font);
  SetBkMode(hdc, TRANSPARENT);

  const int contentTop = ThemedMenuContentTop(state);
  const int contentBottom = ThemedMenuContentBottom(state);
  const int slideOffset = 0;
  const double itemsProgress = GetAnimationValue(hwnd, AnimChannel::Items, 1);
  SaveDC(hdc);
  IntersectClipRect(hdc, 0, contentTop, rc.right, contentBottom);
  for (int i = FirstMenuRowAt(state, state->scrollY);
       i < (int)state->items.size(); ++i) {
    int top =
        ThemedMenuItemTop(state, i) - state->scrollY + contentTop + slideOffset;
    int itemHeight = MenuRowHeight(state, i);
    if (top >= contentBottom)
      break;
    if (top + itemHeight <= contentTop)
      continue;
    double itemProgress = ItemEntrance(
        itemsProgress, std::max(0, i - state->scrollY / THEMED_MENU_ITEM_H));
    if (state->items[i].separator) {
      DrawSoftDivider(hdc, 12, rc.right - 12, top + 6);
      continue;
    }

    RECT itemRc{6, top, rc.right - 6, top + itemHeight};
    if (i == state->hover) {
      double hot = GetAnimationValue(hwnd, AnimChannel::Hover, 1.0);
      SetDCBrushColor(hdc, BlendColor(fill, hover, hot));
      HGDIOBJ oldPen = SelectObject(hdc, GetStockObject(NULL_PEN));
      HGDIOBJ oldBrush = SelectObject(hdc, dcBrush);
      RoundRect(hdc, itemRc.left, itemRc.top, itemRc.right, itemRc.bottom, 12,
                12);
      SelectObject(hdc, oldBrush);
      SelectObject(hdc, oldPen);
    }

    RECT textRc = itemRc;
    textRc.left += 16;
    textRc.right -= state->scrollable ? 26 : 16;
    if (state->comboAnchor) {
      textRc.left += 20;
      if (i == state->checkedIndex) {
        HPEN tick = CreatePen(PS_SOLID, 2, Ui().COLOR_ACCENT);
        HGDIOBJ old = SelectObject(hdc, tick);
        int middle = top + itemHeight / 2;
        MoveToEx(hdc, 15, middle, nullptr);
        LineTo(hdc, 19, middle + 4);
        LineTo(hdc, 26, middle - 4);
        SelectObject(hdc, old);
        DeleteObject(tick);
      }
    }
    SetTextColor(hdc,
                 BlendColor(Ui().COLOR_MUTED, Ui().COLOR_TEXT, itemProgress));
    RECT measured{0, 0, textRc.right - textRc.left, 0};
    DrawTextW(hdc, state->items[i].text.c_str(), -1, &measured,
              DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    textRc.top += (itemHeight - measured.bottom) / 2;
    DrawTextW(hdc, state->items[i].text.c_str(), -1, &textRc,
              DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
  }
  RestoreDC(hdc, -1);

  if (state->scrollable && state->contentHeight > 0) {
    RECT track{rc.right - 9, rc.top + 8, rc.right - 5, rc.bottom - 8};
    SetDCBrushColor(hdc, Ui().COLOR_PANEL);
    FillRect(hdc, &track, dcBrush);

    RECT thumb = ThemedMenuScrollThumb(state);
    SetDCBrushColor(hdc, Ui().COLOR_ACCENT);
    FillRect(hdc, &thumb, dcBrush);
  }

  SelectObject(hdc, oldFont);

  HGDIOBJ oldPen = SelectObject(hdc, GetStockObject(DC_PEN));
  HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(HOLLOW_BRUSH));
  SetDCPenColor(hdc, border);
  // The rounded surface and shadow carry the popup boundary.
  SelectObject(hdc, oldBrush);
  SelectObject(hdc, oldPen);
}

void ReleaseThemedMenuBuffer(ThemedMenuState *state) {
  if (!state)
    return;
  if (state->bufferDc && state->bufferOldBitmap) {
    SelectObject(state->bufferDc, state->bufferOldBitmap);
  }
  if (state->bufferBitmap)
    DeleteObject(state->bufferBitmap);
  if (state->bufferDc)
    DeleteDC(state->bufferDc);
  state->bufferDc = nullptr;
  state->bufferBitmap = nullptr;
  state->bufferOldBitmap = nullptr;
  state->bufferWidth = 0;
  state->bufferHeight = 0;
}

bool EnsureThemedMenuBuffer(HDC target, ThemedMenuState *state, int width,
                            int height) {
  if (!state || !target || width <= 0 || height <= 0)
    return false;
  if (state->bufferDc && state->bufferBitmap && state->bufferWidth == width &&
      state->bufferHeight == height) {
    return true;
  }
  ReleaseThemedMenuBuffer(state);
  state->bufferDc = CreateCompatibleDC(target);
  if (!state->bufferDc)
    return false;
  state->bufferBitmap = CreateCompatibleBitmap(target, width, height);
  if (!state->bufferBitmap) {
    ReleaseThemedMenuBuffer(state);
    return false;
  }
  state->bufferOldBitmap = SelectObject(state->bufferDc, state->bufferBitmap);
  if (!state->bufferOldBitmap || state->bufferOldBitmap == HGDI_ERROR) {
    state->bufferOldBitmap = nullptr;
    ReleaseThemedMenuBuffer(state);
    return false;
  }
  state->bufferWidth = width;
  state->bufferHeight = height;
  return true;
}

void PaintThemedPopupMenu(HWND hwnd, HDC hdc, ThemedMenuState *state) {
  RECT rc{};
  GetClientRect(hwnd, &rc);
  int width = std::max(1, (int)(rc.right - rc.left));
  int height = std::max(1, (int)(rc.bottom - rc.top));

  if (!EnsureThemedMenuBuffer(hdc, state, width, height)) {
    PaintThemedPopupMenuContent(hwnd, hdc, state);
    return;
  }
  RECT dirty = rc;
  if (GetClipBox(hdc, &dirty) == ERROR)
    dirty = rc;
  int saved = SaveDC(state->bufferDc);
  if (saved) {
    IntersectClipRect(state->bufferDc, dirty.left, dirty.top, dirty.right,
                      dirty.bottom);
    PaintThemedPopupMenuContent(hwnd, state->bufferDc, state);
    RestoreDC(state->bufferDc, saved);
  }
  if (!saved || !BitBlt(hdc, dirty.left, dirty.top, dirty.right - dirty.left,
                        dirty.bottom - dirty.top, state->bufferDc, dirty.left,
                        dirty.top, SRCCOPY))
    PaintThemedPopupMenuContent(hwnd, hdc, state);
}

} // namespace attendance
