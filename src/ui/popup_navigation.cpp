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
int MenuRowHeight(const ThemedMenuState *state, int index) {
  if (state->items[index].separator)
    return THEMED_MENU_SEPARATOR_H;
  return index < (int)state->itemHeights.size() ? state->itemHeights[index]
                                                : THEMED_MENU_ITEM_H;
}
RECT ThemedMenuScrollThumb(const ThemedMenuState *state) {
  int trackH = std::max(1, state->height - 16);
  int height = std::clamp(
      (int)std::lround(
          trackH * (state->height / (double)std::max(1, state->contentHeight))),
      std::min(34, trackH), trackH);
  int top =
      8 + (state->maxScrollY > 0
               ? (int)std::lround((trackH - height) *
                                  (state->scrollY / (double)state->maxScrollY))
               : 0);
  return RECT{state->width - 9, top, state->width - 5, top + height};
}
int ThemedMenuItemTop(const ThemedMenuState *state, int index) {
  if (index >= 0 && index < (int)state->itemTops.size())
    return state->itemTops[index];
  int y = THEMED_MENU_PAD_Y;
  for (int i = 0; i < index; ++i) {
    y += MenuRowHeight(state, i);
  }
  return y;
}

int ThemedMenuTotalHeight(const ThemedMenuState *state) {
  int height = THEMED_MENU_PAD_Y * 2;
  for (int i = 0; i < (int)state->items.size(); ++i)
    height += MenuRowHeight(state, i);
  return height;
}

int ThemedMenuContentTop(const ThemedMenuState *state) {
  (void)state;
  return 0;
}

int ThemedMenuContentBottom(const ThemedMenuState *state) {
  if (!state)
    return 0;
  return state->height;
}

int FirstMenuRowAt(const ThemedMenuState *state, int y) {
  const auto &tops = state->itemTops;
  if (tops.empty() || tops.size() != state->items.size())
    return 0;
  auto it = std::upper_bound(tops.begin(), tops.end(), y);
  return it == tops.begin() ? 0 : static_cast<int>(it - tops.begin() - 1);
}

int ThemedMenuHitTest(ThemedMenuState *state, int y) {
  if (!state || y < ThemedMenuContentTop(state) ||
      y >= ThemedMenuContentBottom(state))
    return -1;
  int contentY = y - ThemedMenuContentTop(state) + state->scrollY;
  const int first = FirstMenuRowAt(state, contentY);
  for (int i = first; i < (int)state->items.size(); ++i) {
    int top = ThemedMenuItemTop(state, i);
    if (top > contentY)
      break;
    int height = MenuRowHeight(state, i);
    if (contentY >= top && contentY < top + height) {
      return state->items[i].separator ? -1 : i;
    }
  }
  return -1;
}

void ScrollThemedMenu(HWND hwnd, ThemedMenuState *state, int delta) {
  if (!hwnd || !state || !state->scrollable || delta == 0)
    return;
  int next = std::clamp(state->scrollY + delta, 0, state->maxScrollY);
  if (next == state->scrollY)
    return;
  state->scrollY = next;
  state->smoothScrollStartY = next;
  state->smoothScrollCurrentY = next;
  state->smoothScrollTargetY = next;
  state->smoothScrollStartMs = 0;
  if (!state->keyboardMode)
    state->hover = -1;
  StartAnimation(hwnd, AnimChannel::Hover, 0.0, 80);
  InvalidateRect(hwnd, nullptr, FALSE);
}

int WheelScrollLineCount() {
  UINT lines = 3;
  if (!SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0))
    return 3;
  if (lines == WHEEL_PAGESCROLL)
    return 6;
  return std::clamp((int)lines, 1, 12);
}

void QueueThemedMenuSmoothScroll(HWND hwnd, ThemedMenuState *state,
                                 int wheelDelta) {
  if (!hwnd || !state || !state->scrollable || wheelDelta == 0)
    return;
  double pixelDelta = -(double)wheelDelta / WHEEL_DELTA *
                      WheelScrollLineCount() * THEMED_MENU_ITEM_H;
  if (!Settings().smoothScrollingEnabled ||
      Settings().animationLevel == AnimationLevel::Off) {
    int immediateDelta = (int)std::lround(pixelDelta);
    if (immediateDelta == 0)
      immediateDelta = wheelDelta < 0 ? 1 : -1;
    ScrollThemedMenu(hwnd, state, immediateDelta);
    return;
  }

  uint64_t now = AnimationNowMs();
  if (state->smoothScrollStartMs != 0 && state->smoothScrollDurationMs > 0) {
    double elapsed = (double)(now - state->smoothScrollStartMs) /
                     state->smoothScrollDurationMs;
    double eased = CubicBezierEase(elapsed, 0.22, 1.0, 0.36, 1.0);
    state->smoothScrollCurrentY =
        state->smoothScrollStartY +
        (state->smoothScrollTargetY - state->smoothScrollStartY) * eased;
  } else {
    state->smoothScrollCurrentY = state->scrollY;
  }
  state->smoothScrollStartY = state->smoothScrollCurrentY;
  state->smoothScrollTargetY = std::clamp(
      state->smoothScrollTargetY + pixelDelta, 0.0, (double)state->maxScrollY);
  if (std::abs(state->smoothScrollTargetY - state->smoothScrollStartY) < 0.5)
    return;
  double distance =
      std::abs(state->smoothScrollTargetY - state->smoothScrollStartY);
  bool precisionInput = std::abs(wheelDelta) < WHEEL_DELTA;
  state->smoothScrollDurationMs =
      precisionInput
          ? (uint32_t)std::clamp(80.0 + distance * 0.18, 90.0, 150.0)
          : (uint32_t)std::clamp(170.0 + distance * 0.16, 190.0, 260.0);
  state->smoothScrollStartMs = now;
  RestartAnimation(hwnd, AnimChannel::SmoothScroll, 1.0,
                   state->smoothScrollDurationMs);
  if (!state->keyboardMode)
    state->hover = -1;
  StartAnimation(hwnd, AnimChannel::Hover, 0.0, 80);
}

void UpdateThemedMenuSmoothScroll(HWND hwnd, ThemedMenuState *state) {
  if (!hwnd || !state || !Settings().smoothScrollingEnabled)
    return;
  uint64_t now = AnimationNowMs();
  double progress = state->smoothScrollDurationMs == 0
                        ? 1.0
                        : (double)(now - state->smoothScrollStartMs) /
                              state->smoothScrollDurationMs;
  double eased = CubicBezierEase(progress, 0.22, 1.0, 0.36, 1.0);
  state->smoothScrollCurrentY =
      state->smoothScrollStartY +
      (state->smoothScrollTargetY - state->smoothScrollStartY) * eased;
  int next = (int)std::lround(state->smoothScrollCurrentY);
  next = std::clamp(next, 0, state->maxScrollY);
  if (next != state->scrollY) {
    state->scrollY = next;
    InvalidateRect(hwnd, nullptr, FALSE);
  }
  if (progress >= 1.0) {
    state->smoothScrollCurrentY = state->smoothScrollTargetY;
    state->scrollY = (int)std::lround(state->smoothScrollTargetY);
    state->smoothScrollStartMs = 0;
  }
}

int FindThemedMenuItem(const ThemedMenuState *state, int start, int direction) {
  if (!state || state->items.empty() || direction == 0)
    return -1;
  int index = start;
  for (int tries = 0; tries < (int)state->items.size(); ++tries) {
    index += direction;
    if (index < 0 || index >= (int)state->items.size())
      return -1;
    if (!state->items[index].separator)
      return index;
  }
  return -1;
}

int FirstThemedMenuItem(const ThemedMenuState *state) {
  return FindThemedMenuItem(state, -1, 1);
}

int LastThemedMenuItem(const ThemedMenuState *state) {
  return state ? FindThemedMenuItem(state, (int)state->items.size(), -1) : -1;
}

int UpdateThemedMenuTypeAhead(ThemedMenuState &state, wchar_t character,
                              uint64_t now) {
  if (state.items.empty())
    return -1;
  character = (wchar_t)towupper(character);
  bool fresh = now - state.typeAheadMs > 1000 || state.typeAhead.size() >= 64;
  bool cycle =
      state.typeAhead.size() == 1 && state.typeAhead.front() == character;
  if (fresh || cycle)
    state.typeAhead.clear();
  state.typeAheadMs = now;
  state.typeAhead.push_back(character);
  auto find = [&](bool next) {
    int count = (int)state.items.size();
    int start = std::max(0, state.hover + (next ? 1 : 0));
    for (int attempt = 0; attempt < count; ++attempt) {
      int index = (start + attempt) % count;
      if (state.items[index].separator)
        continue;
      auto text = state.items[index].text;
      std::transform(text.begin(), text.end(), text.begin(),
                     [](wchar_t ch) { return (wchar_t)towupper(ch); });
      if (text.rfind(state.typeAhead, 0) == 0)
        return index;
    }
    return -1;
  };
  int match = find(state.typeAhead.size() == 1);
  if (match < 0 && state.typeAhead.size() > 1) {
    state.typeAhead.assign(1, character);
    match = find(true);
  }
  return match;
}

void EnsureThemedMenuItemVisible(HWND hwnd, ThemedMenuState *state, int index) {
  if (!hwnd || !state || index < 0 || index >= (int)state->items.size() ||
      !state->scrollable)
    return;
  state->smoothScrollStartY = state->scrollY;
  state->smoothScrollCurrentY = state->scrollY;
  state->smoothScrollTargetY = state->scrollY;
  state->smoothScrollStartMs = 0;
  int top = ThemedMenuItemTop(state, index);
  int bottom = top + (MenuRowHeight(state, index));
  int viewportHeight =
      std::max(1, ThemedMenuContentBottom(state) - ThemedMenuContentTop(state));
  int next = state->scrollY;
  if (top < next)
    next = top;
  else if (bottom > next + viewportHeight)
    next = bottom - viewportHeight;
  next = std::clamp(next, 0, state->maxScrollY);
  if (next != state->scrollY) {
    state->scrollY = next;
    state->smoothScrollStartY = next;
    state->smoothScrollCurrentY = next;
    state->smoothScrollTargetY = next;
    state->smoothScrollStartMs = 0;
    InvalidateRect(hwnd, nullptr, FALSE);
  }
}

void SelectThemedMenuItem(HWND hwnd, ThemedMenuState *state, int index) {
  if (!hwnd || !state || index < 0 || index >= (int)state->items.size() ||
      state->items[index].separator)
    return;
  state->keyboardMode = true;
  state->hover = index;
  EnsureThemedMenuItemVisible(hwnd, state, index);
  StartAnimation(hwnd, AnimChannel::Hover, 1.0, 90);
  InvalidateRect(hwnd, nullptr, FALSE);
}

RECT ThemedMenuItemRect(HWND hwnd, const ThemedMenuState *state, int index) {
  RECT rc{};
  GetClientRect(hwnd, &rc);
  if (!state || index < 0 || index >= (int)state->items.size() ||
      state->items[index].separator) {
    return rc;
  }
  int slideOffset = 0;
  int top = ThemedMenuItemTop(state, index) - state->scrollY +
            ThemedMenuContentTop(state) + slideOffset;
  return RECT{6, top, rc.right - 6, top + MenuRowHeight(state, index)};
}

} // namespace attendance
