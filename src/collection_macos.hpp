#pragma once
#import <AppKit/AppKit.h>
#include "desktop_host.hpp"
#include "collection_peer.hpp"
#include "icon_macos.hpp"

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
