#pragma once
#import <AppKit/AppKit.h>
#include "xn/ui.hpp"

static inline NSBitmapImageRep* rasterRep(const xn::ui::IconRaster& raster) {
    auto* rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
        pixelsWide:raster.width pixelsHigh:raster.height bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
        isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bitmapFormat:NSBitmapFormatAlphaNonpremultiplied
        bytesPerRow:raster.width*4 bitsPerPixel:32];
    if (rep) {
        auto* pixel=rep.bitmapData;
        for (auto argb : raster.pixels) {
            *pixel++=(argb>>16)&255; *pixel++=(argb>>8)&255;
            *pixel++=argb&255; *pixel++=argb>>24;
        }
    }
    return rep;
}

namespace xn::desktop {
inline NSImage* iconImage(const ui::Icon& icon, int side) {
    NSImage* image = [[NSImage alloc] initWithSize:NSMakeSize(side, side)];
    const ui::IconRaster* previous = nullptr;
    for (int density : {1, 2}) {
        const auto* raster = icon.rasterFor(side * density);
        if (!raster || raster == previous) continue;
        previous = raster;
        auto* rep=rasterRep(*raster);
        if (!rep) continue;
        rep.size = image.size;
        [image addRepresentation:rep];
    }
    return previous ? image : nil;
}
}
