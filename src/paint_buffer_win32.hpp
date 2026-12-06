#pragma once

#include <windows.h>

namespace xn::ui::win32 {

class PaintBuffer {
public:
    PaintBuffer() = default;
    PaintBuffer(const PaintBuffer&) = delete;
    PaintBuffer& operator=(const PaintBuffer&) = delete;
    ~PaintBuffer() {
        if (dc_) DeleteDC(dc_);
        if (bitmap_) DeleteObject(bitmap_);
    }

    template<class Draw>
    void present(HWND window, HDC screen, RECT dirty, Draw draw) {
        if (IsRectEmpty(&dirty)) return;
        RECT r{};
        GetClientRect(window, &r);
        if (!reserve(screen, r.right, r.bottom)) { draw(screen); return; }
        const int saved = SaveDC(dc_);
        IntersectClipRect(dc_, dirty.left, dirty.top, dirty.right, dirty.bottom);
        draw(dc_);
        RestoreDC(dc_, saved);
        BitBlt(screen, dirty.left, dirty.top, dirty.right - dirty.left, dirty.bottom - dirty.top,
               dc_, dirty.left, dirty.top, SRCCOPY);
    }

private:
    HDC dc_ = nullptr;
    HBITMAP bitmap_ = nullptr;
    SIZE capacity_{};

    bool reserve(HDC screen, int width, int height) {
        if (!dc_) dc_ = CreateCompatibleDC(screen);
        if (!dc_) return false;
        if (width <= capacity_.cx && height <= capacity_.cy) return bitmap_ != nullptr;
        // Leave room for small steps of a live resize.
        SIZE next{(width + 63) / 64 * 64, (height + 63) / 64 * 64};
        HBITMAP image = CreateCompatibleBitmap(screen, next.cx, next.cy);
        if (!image) return false;
        if (!SelectObject(dc_, image)) { DeleteObject(image); return false; }
        if (bitmap_) DeleteObject(bitmap_);
        bitmap_ = image;
        capacity_ = next;
        return true;
    }
};

} // namespace xn::ui::win32
