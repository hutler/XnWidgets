#pragma once
#include "xn/ui.hpp"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <cstdlib>

namespace xn::desktop {
// Shared by skinned form controls, collections and popup rows.
template<class Background, class ColorLookup>
void drawRaster(Display* display, Drawable handle, GC gc, const ui::IconRaster& raster,
                int left, int top, int w, int h, Background backdrop, ColorLookup color, unsigned opacity = 255) {
    if (w <= 0 || h <= 0) return;
    const int screen = DefaultScreen(display);
    Visual* visual = DefaultVisual(display, screen);
    XImage* image = XCreateImage(display, visual, DefaultDepth(display, screen), ZPixmap, 0,
                                 nullptr, w, h, 32, 0);
    if (!image) return;
    image->data = static_cast<char*>(std::calloc(h, image->bytes_per_line));
    if (image->data) {
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const auto argb = raster.pixels[(size_t(y)*raster.height/h)*raster.width + size_t(x)*raster.width/w];
                const auto alpha = (argb >> 24) * opacity / 255;
                const auto background = backdrop(x,y);
                auto channel = [&](int shift) {
                    return (((argb >> shift & 255) * alpha + (background >> shift & 255) * (255 - alpha)) / 255);
                };
                auto packed = [](unsigned value, unsigned long mask) {
                    const unsigned long unit = mask & -mask;
                    return unit ? ((value * (mask / unit) + 127) / 255) * unit : 0ul;
                };
                unsigned long pixel = visual->c_class == TrueColor ?
                    packed(channel(16), visual->red_mask) | packed(channel(8), visual->green_mask) | packed(channel(0), visual->blue_mask) :
                    color(channel(16) << 16 | channel(8) << 8 | channel(0));
                XPutPixel(image, x, y, pixel);
            }
        }
        XPutImage(display, handle, gc, image, 0, 0, left, top, w, h);
    }
    XDestroyImage(image);
}
} // namespace xn::desktop
