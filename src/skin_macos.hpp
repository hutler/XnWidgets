#pragma once
#import <AppKit/AppKit.h>
#include "xn/skin_artwork.hpp"
#include <algorithm>

namespace xn::desktop {
// Each mounted view keeps at most one source image per state. Retina scaling is
// handled by AppKit in logical coordinates, including when a window moves screens.
class MacAtlas {
    std::shared_ptr<const ui::SkinAtlas> atlas_;
    NSImage* images_[4]{};
    NSImage* makeImage(int row) const {
        int side = atlas_->tile;
        auto* rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:side pixelsHigh:side
            bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
            bytesPerRow:side*4 bitsPerPixel:32];
        if (!rep) return nil;
        auto* bytes = rep.bitmapData;
        for (int i = 0; i < side*side; ++i) {
            auto c = atlas_->pixels[row*side*side+i];
            *bytes++ = c >> 16; *bytes++ = c >> 8; *bytes++ = c; *bytes++ = 255;
        }
        auto* image = [[NSImage alloc] initWithSize:NSMakeSize(side, side)];
        [image addRepresentation:[rep bitmapImageRepByRetaggingWithColorSpace:NSColorSpace.sRGBColorSpace] ?: rep];
        return image;
    }
public:
    void set(const std::shared_ptr<const ui::SkinArtwork>& art, ui::SkinAtlas ui::SkinArtwork::* part) {
        const auto* atlas = art ? &(art.get()->*part) : nullptr;
        if (atlas == atlas_.get()) return;
        atlas_ = {art, atlas};
        for (auto& image : images_) image = nil;
    }
    ui::Color text(int row) const { return atlas_->text[row]; }
    ui::Color center(int row) const { return atlas_->center(row); }
    bool draw(NSRect rect, int row, double scale = 1) {
        if (!atlas_ || !atlas_->valid() || NSIsEmptyRect(rect) ||
            NSWorkspace.sharedWorkspace.accessibilityDisplayShouldIncreaseContrast) return false;
        if (!images_[row]) images_[row] = makeImage(row);
        auto* image = images_[row];
        if (!image) return false;
        const CGFloat side = atlas_->tile, border = atlas_->border;
        const CGFloat dx = std::min(border * scale, NSWidth(rect)/2);
        const CGFloat dy = std::min(border * scale, NSHeight(rect)/2);
        const CGFloat x[] = {NSMinX(rect), NSMinX(rect)+dx, NSMaxX(rect)-dx, NSMaxX(rect)};
        const CGFloat y[] = {NSMinY(rect), NSMinY(rect)+dy, NSMaxY(rect)-dy, NSMaxY(rect)};
        const CGFloat s[] = {0, border, side-border, side};
        NSDictionary* hints = @{NSImageHintInterpolation: @(NSImageInterpolationNone)};
        const bool flipped = NSGraphicsContext.currentContext.isFlipped;
        for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i) {
            if (x[i+1] <= x[i] || y[j+1] <= y[j]) continue;
            auto source = NSMakeRect(s[i], flipped ? side-s[j+1] : s[j], s[i+1]-s[i], s[j+1]-s[j]);
            [image drawInRect:NSMakeRect(x[i], y[j], x[i+1]-x[i], y[j+1]-y[j]) fromRect:source
                operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:hints];
        }
        return true;
    }
};
}
