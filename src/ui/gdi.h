#pragma once
#include "core/platform.h"
#include <memory>

namespace attendance {
struct DeleteGdi {
  void operator()(HGDIOBJ value) const noexcept { DeleteObject(value); }
};
template <class T>
using OwnedGdi = std::unique_ptr<std::remove_pointer_t<T>, DeleteGdi>;
class WindowDC {
  HWND window;
  HDC handle;

public:
  explicit WindowDC(HWND hwnd) : window(hwnd), handle(GetDC(hwnd)) {}
  WindowDC(const WindowDC &) = delete;
  ~WindowDC() {
    if (handle)
      ReleaseDC(window, handle);
  }
  HDC get() const { return handle; }
};
class Selection {
  HDC dc;
  HGDIOBJ old;

public:
  Selection(HDC target, HGDIOBJ object)
      : dc(target), old(SelectObject(target, object)) {}
  Selection(const Selection &) = delete;
  explicit operator bool() const { return old && old != HGDI_ERROR; }
  ~Selection() {
    if (*this)
      SelectObject(dc, old);
  }
};
class PaintBuffer {
  HDC dc{};
  HBITMAP bitmap{};
  HGDIOBJ previous{};
  int width{}, height{};

public:
  PaintBuffer() = default;
  PaintBuffer(const PaintBuffer &) = delete;
  void reset() {
    if (dc) {
      if (previous)
        SelectObject(dc, previous);
      DeleteDC(dc);
      dc = nullptr;
    }
    if (bitmap)
      DeleteObject(bitmap);
    bitmap = nullptr;
    previous = nullptr;
  }
  ~PaintBuffer() { reset(); }
  HDC get(HDC target, int w, int h, bool grow = false) {
    if (w <= 0 || h <= 0 || (long long)w * h > 16777216)
      return nullptr;
    if (dc && (grow ? width >= w && height >= h : width == w && height == h))
      return dc;
    reset();
    dc = CreateCompatibleDC(target);
    bitmap = dc ? CreateCompatibleBitmap(target, w, h) : nullptr;
    previous = bitmap ? SelectObject(dc, bitmap) : nullptr;
    if (!previous || previous == HGDI_ERROR) {
      previous = nullptr;
      reset();
      return nullptr;
    }
    width = w;
    height = h;
    return dc;
  }
};
} // namespace attendance
