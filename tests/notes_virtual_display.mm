// CI fixture for the macOS WindowServer. Compiled separately from xn_workspace and Notes.
#import <AppKit/AppKit.h>
#include <cstdio>

@protocol DisplayMode
- (id)initWithWidth:(unsigned)width height:(unsigned)height refreshRate:(double)hz;
@end
@protocol TestDisplay
- (id)initWithDescriptor:(id)descriptor;
- (BOOL)applySettings:(id)settings;
- (CGDirectDisplayID)displayID;
@end

int main(int argc,char** argv) {
    if (argc!=2) return 2;
    @autoreleasepool {
        [NSApplication sharedApplication];
        const bool retina=NSScreen.screens.firstObject.backingScaleFactor==1;
        const int scale=retina ? 2 : 1;
        id descriptor=[NSClassFromString(@"CGVirtualDisplayDescriptor") new];
        [descriptor setValuesForKeysWithDictionary:@{
            @"name":@"Notes CI display", @"vendorID":@22587, @"productID":@1,
            @"serialNum":@25, @"serialNumber":@25, @"maxPixelsWide":@(1024*scale),
            @"maxPixelsHigh":@(768*scale), @"sizeInMillimeters":[NSValue valueWithSize:NSMakeSize(270,203)],
            @"queue":dispatch_get_main_queue()
        }];
        id<TestDisplay> display __attribute__((objc_precise_lifetime)) =
            [(id<TestDisplay>)[NSClassFromString(@"CGVirtualDisplay") alloc] initWithDescriptor:descriptor];
        id mode=[(id<DisplayMode>)[NSClassFromString(@"CGVirtualDisplayMode") alloc]
            initWithWidth:1024 height:768 refreshRate:60];
        id settings=[NSClassFromString(@"CGVirtualDisplaySettings") new];
        if (!mode || !display) return 1;
        [settings setValue:@[mode] forKey:@"modes"];
        [settings setValue:@(retina) forKey:@"hiDPI"];
        if (![display applySettings:settings]) return 1;
        CGDisplayConfigRef config=nullptr;
        if (CGBeginDisplayConfiguration(&config)!=kCGErrorSuccess) return 1;
        if (CGConfigureDisplayMirrorOfDisplay(config,display.displayID,kCGNullDirectDisplay)!=kCGErrorSuccess ||
            CGConfigureDisplayOrigin(config,display.displayID,CGRectGetMaxX(CGDisplayBounds(CGMainDisplayID())),0)!=kCGErrorSuccess) {
            CGCancelDisplayConfiguration(config); return 1;
        }
        if (CGCompleteDisplayConfiguration(config,kCGConfigureForSession)!=kCGErrorSuccess) return 1;
        if (auto* ready=std::fopen(argv[1],"w")) std::fclose(ready); else return 1;
        [[NSRunLoop currentRunLoop] run];
    }
}
