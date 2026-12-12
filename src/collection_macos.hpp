#pragma once
#import <AppKit/AppKit.h>
#include "desktop_host.hpp"
#include "collection_peer.hpp"

namespace xn::desktop {
using ViewFactory = NSView* (*)();
inline std::atomic<ViewFactory> rowViewFactory{nullptr}, tileViewFactory{nullptr};
bool routeFormTab(NSView* sender,NSEvent* event);
}
using xn::desktop::routeFormTab;

static inline NSColor* color(std::uint32_t rgb) {
    return [NSColor colorWithSRGBRed:((rgb >> 16) & 255) / 255.0 green:((rgb >> 8) & 255) / 255.0
                                blue:(rgb & 255) / 255.0 alpha:1];
}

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

// Shared canvas and key translation. The two subclasses own all model-specific input.
@interface XNTileView : NSView {
@protected
    xn::ui::Palette palette;
    double scale;
    NSFont* font;
    BOOL enabled;
}
- (BOOL)xnHandlesReturn;
- (BOOL)xnCollectionEnabled;
- (void)configure:(const xn::desktop::Item&)item scale:(double)density font:(NSFont*)face accent:(xn::ui::Color)accent;
- (xn::ui::TilePointer)pointerForEvent:(NSEvent*)e;
- (void)resizeModel;
- (void)paintModel:(const xn::ui::detail::TilePainter&)painter;
- (void)sendKey:(xn::ui::detail::TileKey)key range:(BOOL)range;
- (BOOL)contextKey;
@end
