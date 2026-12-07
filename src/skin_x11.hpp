#pragma once
#include "xn/skin_artwork.hpp"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace xn::desktop {
// Map a destination coordinate to one of the preserved edges or the stretched center.
struct SliceAxis {
    int length, tile, border, edge;
    int source(int p) const {
        if (p < edge) return p * border / edge;
        if (p >= length - edge) return tile - border + (p - length + edge) * border / edge;
        return border + static_cast<int>(static_cast<long long>(p - edge) * (tile - 2 * border) / (length - 2 * edge));
    }
};

inline SliceAxis sliceAxis(int length, const ui::SkinAtlas& atlas, double scale) {
    const int edge = std::clamp<int>(std::lround(atlas.border * scale), 0, length / 2);
    return {length, atlas.tile, atlas.border, edge};
}

template<class Sample>
bool putRgb(Display* d, Drawable target, GC gc, int left, int top, int width, int height, Sample sample) {
    if (width <= 0 || height <= 0) return false;
    const int screen = DefaultScreen(d);
    auto* visual = DefaultVisual(d, screen);
    if (visual->c_class != TrueColor) return false;
    auto* image = XCreateImage(d, visual, DefaultDepth(d, screen), ZPixmap, 0, nullptr, width, height, 32, 0);
    if (!image) return false;
    image->data = static_cast<char*>(std::calloc(height, image->bytes_per_line));
    const bool ready = image->data != nullptr;
    if (ready) {
        auto channel = [](unsigned value, unsigned long mask) {
            const auto unit = mask & -mask;
            return unit ? ((value * (mask / unit) + 127) / 255) * unit : 0ul;
        };
        const bool rgb = visual->red_mask == 0xff0000 && visual->green_mask == 0xff00 && visual->blue_mask == 0xff;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const auto c = sample(x, y);
                XPutPixel(image, x, y, rgb ? c : channel(c >> 16 & 255, visual->red_mask) |
                          channel(c >> 8 & 255, visual->green_mask) | channel(c & 255, visual->blue_mask));
            }
        }
        XPutImage(d, target, gc, image, 0, 0, left, top, width, height);
    }
    XDestroyImage(image);
    return ready;
}

inline bool drawAtlas(Display* d, Drawable target, GC gc, int x, int y, int w, int h,
                      const ui::SkinAtlas& atlas, int row, double scale) {
    if (!atlas.valid() || w <= 0 || h <= 0) return false;
    const auto columns = sliceAxis(w, atlas, scale), rows = sliceAxis(h, atlas, scale);
    return putRgb(d, target, gc, x, y, w, h, [&](int dx, int dy) {
        return atlas.pixels[(row * atlas.tile + rows.source(dy)) * atlas.tile + columns.source(dx)];
    });
}
}
