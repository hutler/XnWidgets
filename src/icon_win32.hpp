#pragma once

#include "xn/ui.hpp"
#include <windows.h>
#include <algorithm>

namespace xn::ui::win32 {
// GDI alpha blending and 32-bit image lists both use premultiplied BGRA.
inline HBITMAP alphaBitmap(const IconRaster& image, int stride, int rows, int width, int height) {
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), stride, -rows, 1, 32, BI_RGB};
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap) return nullptr;
    auto* out = static_cast<Color*>(bits);
    std::fill_n(out, size_t(stride) * rows, 0u);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto sx = size_t(x) * image.width / width, sy = size_t(y) * image.height / height;
            const Color p = image.pixels[sy * image.width + sx];
            const auto alpha = p >> 24;
            auto channel = [&](unsigned shift) { return (((p >> shift & 255) * alpha + 127) / 255) << shift; };
            out[size_t(y + (rows - height) / 2) * stride + x + (stride - width) / 2] =
                (alpha << 24) | channel(16) | channel(8) | channel(0);
        }
    }
    return bitmap;
}

inline HBITMAP iconBitmap(const IconRaster& image,int side,int width,int height) {
    return alphaBitmap(image,side,side,width,height);
}

inline void drawIcon(HDC dc, const Icon& resource, int left, int top, int side, BYTE opacity = 255) {
    const auto* raster = resource.rasterFor(side);
    if (!raster || side < 1) return;
    HBITMAP bitmap = iconBitmap(*raster, side, side, side);
    if (!bitmap) return;
    if (HDC source = CreateCompatibleDC(dc)) {
        auto previous = SelectObject(source, bitmap);
        GdiAlphaBlend(dc, left, top, side, side, source, 0, 0, side, side, {AC_SRC_OVER, 0, opacity, AC_SRC_ALPHA});
        SelectObject(source, previous);
        DeleteDC(source);
    }
    DeleteObject(bitmap);
}
}
