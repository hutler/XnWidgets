#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include "xn/ui.hpp"
#include "xn/extensions/skins.hpp"
#include <cmath>
#include <iostream>

namespace {
bool increased = false;
BOOL contrast(id, SEL) { return increased; }
bool contains(NSView* view, xn::ui::Color rgb) {
    auto* rep = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:rep];
    for (NSInteger y=0; y<rep.pixelsHigh; ++y) {
        auto* c = [[rep colorAtX:rep.pixelsWide/3 y:y] colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
        if (std::abs(c.redComponent*255-(rgb>>16&255)) < 2 && std::abs(c.greenComponent*255-(rgb>>8&255)) < 2 &&
            std::abs(c.blueComponent*255-(rgb&255)) < 2) return true;
    }
    if (!increased) {
        [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"skin-button.png" atomically:YES];
        NSLog(@"Missing %06x in %@, cache %ld x %ld", rgb, view, (long)rep.pixelsWide,(long)rep.pixelsHigh);
    }
    return false;
}
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    @autoreleasepool {
        using namespace xn::ui;
        [NSApplication sharedApplication];
        // Change only this test process's answer to the AppKit preference query.
        auto method = class_getInstanceMethod(NSWorkspace.class, @selector(accessibilityDisplayShouldIncreaseContrast));
        auto original = method_setImplementation(method, reinterpret_cast<IMP>(contrast));
        auto pack = xn::skins::load(argv[1]);
        Form form;
        form.title = L"Cobalt buttons";
        form.theme.artwork = pack.artwork;
        auto disabled = button(3,L"Disabled");
        disabled.enabled = false;
        form.content = column({button(1,L"Change scale"), disabled, button(2,L"Close")});
        bool action = false;
        form.onAction = [&](FormView& view, Id id) {
            if (id == 1) { view.setScale(150); action = true; }
            if (id == 2) view.close();
        };
        __block bool verified = false;
        auto* timer = [NSTimer scheduledTimerWithTimeInterval:0.03 repeats:YES block:^(NSTimer* t) {
            for (NSWindow* w in NSApp.windows) {
                if (![w.title isEqualToString:@"Cobalt buttons"] || w.contentView.subviews.count != 3) continue;
                [t invalidate];
                NSButton* change = (NSButton*)w.contentView.subviews[0];
                NSButton* off = (NSButton*)w.contentView.subviews[1];
                auto height = NSHeight(change.frame);
                bool initial = contains(off,0x8c9da7);
                [change performClick:nil];
                bool scaled = NSHeight(change.frame) == 1.5*height && contains(off,0x8c9da7);
                increased = true;
                [NSWorkspace.sharedWorkspace.notificationCenter postNotificationName:
                    NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:NSWorkspace.sharedWorkspace];
                bool fallback = !contains(off,0x8c9da7);
                verified = initial && scaled && fallback && [change.accessibilityLabel isEqualToString:@"Change scale"];
                if (!verified) std::cerr << "initial/scale/contrast " << initial << scaled << fallback << '\n';
                [(NSButton*)w.contentView.subviews[2] performClick:nil];
                break;
            }
        }];
        const auto result = run(std::move(form));
        [timer invalidate];
        method_setImplementation(method,original);
        return result || !verified || !action;
    }
}
