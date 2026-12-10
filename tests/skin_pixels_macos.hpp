#pragma once
#import <AppKit/AppKit.h>
#include "xn/theme.hpp"
#include <cstdlib>

// The captured bitmap carries the display ICC profile. Compare in the palette's sRGB space;
// an 8-bit display round trip can shift a channel by one code value.
inline bool appKitInk(NSView* view, NSRect bounds, xn::ui::Color rgb, bool expected, NSString* diagnostic) {
    auto* rep = [view bitmapImageRepForCachingDisplayInRect:bounds];
    [view cacheDisplayInRect:bounds toBitmapImageRep:rep];
    auto* srgb=[rep bitmapImageRepByConvertingToColorSpace:NSColorSpace.sRGBColorSpace renderingIntent:NSColorRenderingIntentRelativeColorimetric];
    if (!srgb || srgb.bitsPerSample!=8) {
        NSLog(@"Cannot obtain an 8-bit sRGB capture from %@",rep.colorSpace);
        return !expected;
    }
    bool found = false;
    for (NSInteger y = 0; !found && y < srgb.pixelsHigh; ++y) {
        for (NSInteger x = 4; !found && x < srgb.pixelsWide; x += 8) {
            NSUInteger sample[5]{};
            [srgb getPixel:sample atX:x y:y];
            auto near=[](NSUInteger a,unsigned b){return std::abs(int(a)-int(b))<=1;};
            found=near(sample[0],(rgb>>16)&255) && near(sample[1],(rgb>>8)&255) && near(sample[2],rgb&255);
        }
    }
    if (expected != found) {
        [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:diagnostic atomically:YES];
        NSLog(@"Expected %06x present=%d in %@, cache %ld x %ld, %ld bpc",rgb,expected,view,
              (long)rep.pixelsWide,(long)rep.pixelsHigh,(long)rep.bitsPerSample);
    }
    return found;
}
