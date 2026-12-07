#pragma once
#import <AppKit/AppKit.h>
#include "xn/theme.hpp"

// Check encoded pixels in the backing-store capture. Converting a cached device
// color through the runner's display profile would change the reference RGB values.
inline bool appKitInk(NSView* view, NSRect bounds, xn::ui::Color rgb, bool expected, NSString* diagnostic) {
    auto* rep = [view bitmapImageRepForCachingDisplayInRect:bounds];
    [view cacheDisplayInRect:bounds toBitmapImageRep:rep];
    bool found = false;
    for (NSInteger y = 0; !found && y < rep.pixelsHigh; ++y) {
        for (NSInteger x = 4; !found && x < rep.pixelsWide; x += 8) {
            NSUInteger sample[5]{};
            [rep getPixel:sample atX:x y:y];
            found = sample[0] == (rgb >> 16 & 255) && sample[1] == (rgb >> 8 & 255) && sample[2] == (rgb & 255);
        }
    }
    if (expected != found) {
        [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:diagnostic atomically:YES];
        NSLog(@"Expected %06x present=%d in %@, cache %ld x %ld, %ld bpc",rgb,expected,view,
              (long)rep.pixelsWide,(long)rep.pixelsHigh,(long)rep.bitsPerSample);
    }
    return found;
}
