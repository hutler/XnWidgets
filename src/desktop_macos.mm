#import <AppKit/AppKit.h>
#include "desktop_host.hpp"
#include "xn/ui.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>

@interface XNCloseDelegate : NSObject <NSWindowDelegate>
@property(nonatomic) BOOL closed;
@end
@implementation XNCloseDelegate
- (void)windowWillClose:(NSNotification*)notification { self.closed = YES; }
@end

@interface XNContentView : NSView {
@public
    xn::desktop::Window* owner;
}
@property(nonatomic, strong) NSColor* fill;
- (void)pressed:(NSButton*)sender;
@end
@implementation XNContentView
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)rect {
    [self.fill setFill];
    NSRectFill(rect);
}
- (void)pressed:(NSButton*)sender {
    if (owner && owner->activate) owner->activate(static_cast<int>(sender.tag));
}
@end

namespace xn::desktop {
namespace {
NSImage* buttonImage(const ui::Icon& icon, int side) {
    NSImage* image = [[NSImage alloc] initWithSize:NSMakeSize(side, side)];
    const ui::IconRaster* previous = nullptr;
    for (int density : {1, 2}) {
        const auto* raster = icon.rasterFor(side * density);
        if (!raster || raster == previous) continue;
        previous = raster;
        NSBitmapImageRep* rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
            pixelsWide:raster->width pixelsHigh:raster->height bitsPerSample:8 samplesPerPixel:4
            hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bitmapFormat:NSBitmapFormatAlphaNonpremultiplied
            bytesPerRow:raster->width * 4 bitsPerPixel:32];
        if (!rep) continue;
        auto* pixel = rep.bitmapData;
        for (auto argb : raster->pixels) {
            *pixel++ = (argb >> 16) & 255; *pixel++ = (argb >> 8) & 255;
            *pixel++ = argb & 255; *pixel++ = argb >> 24;
        }
        rep.size = image.size;
        [image addRepresentation:rep];
    }
    return image;
}

NSColor* color(std::uint32_t rgb) {
    return [NSColor colorWithSRGBRed:((rgb >> 16) & 255) / 255.0 green:((rgb >> 8) & 255) / 255.0
                                blue:(rgb & 255) / 255.0 alpha:1];
}
class AppKitWindow final : public Window {
public:
    NSWindow* handle;
    XNContentView* content;
    explicit AppKitWindow(NSWindow* window) : handle(window) {
        content = [[XNContentView alloc] initWithFrame:window.contentView.bounds];
        content.fill = NSColor.windowBackgroundColor;
        content->owner = this;
        window.contentView = content;
    }
    void setTitle(const std::string& title) override {
        handle.title = [NSString stringWithUTF8String:title.c_str()] ?: @"";
    }
    void close() override { [handle close]; }
    void topmost(bool enabled) override { handle.level = enabled ? NSFloatingWindowLevel : NSNormalWindowLevel; }
    void focus(int i) override {
        if (i < 0 || static_cast<size_t>(i) >= content.subviews.count) return;
        NSView* v = content.subviews[i];
        if ([v isKindOfClass:NSButton.class] && ((NSButton*)v).enabled) [handle makeFirstResponder:v];
    }
    void present(const Content& source) override {
        auto model = source;
        NSFont* font = [NSFont systemFontOfSize:model.fontSize];
        model.layout([&](const std::string& text) {
            NSString* caption = [NSString stringWithUTF8String:text.c_str()];
            return int(std::ceil([caption sizeWithAttributes:@{NSFontAttributeName:font}].width));
        });
        content.fill = color(model.background);
        content.needsDisplay = YES;
        for (size_t i = 0; i < model.items.size(); ++i) {
            const auto& item = model.items[i];
            NSControl* ctrl;
            if (i < content.subviews.count) {
                ctrl = (NSControl*)content.subviews[i];
            } else {
                ctrl = item.button ? (NSControl*)[NSButton buttonWithTitle:@"" target:content action:@selector(pressed:)]
                                   : (NSControl*)[NSTextField labelWithString:@""];
                ctrl.tag = static_cast<NSInteger>(i);
                [content addSubview:ctrl];
            }
            NSString* caption = [NSString stringWithUTF8String:item.text.c_str()] ?: @"";
            ctrl.enabled = item.enabled;
            ctrl.font = font;
            ctrl.autoresizingMask = item.tool ? NSViewMaxXMargin : NSViewWidthSizable;
            ctrl.frame = NSMakeRect(item.left, item.top, item.tool ? item.width :
                std::max<CGFloat>(1, content.bounds.size.width - 2 * model.padding), item.height);
            if (item.button) {
                NSButton* button = (NSButton*)ctrl;
                button.bezelColor = color(item.background);
                button.attributedTitle = [[NSAttributedString alloc] initWithString:caption
                    attributes:@{NSForegroundColorAttributeName: color(item.foreground),
                                 NSFontAttributeName: ctrl.font}];
                button.image = item.icon ? buttonImage(*item.icon, item.iconSize) : nil;
                button.imagePosition = item.iconOnly ? NSImageOnly : item.icon ? NSImageLeading : NSNoImage;
                button.toolTip = item.tooltip.empty() ? nil : [NSString stringWithUTF8String:item.tooltip.c_str()];
                [button setAccessibilityLabel:caption];
                if (item.shortcut) {
                    unichar key = static_cast<unichar>(std::tolower(item.shortcut));
                    button.keyEquivalent = [NSString stringWithCharacters:&key length:1];
                    button.keyEquivalentModifierMask = (item.ctrl ? NSEventModifierFlagCommand : 0) |
                        (item.shift ? NSEventModifierFlagShift : 0) | (item.alt ? NSEventModifierFlagOption : 0);
                }
            } else {
                NSTextField* field = (NSTextField*)ctrl;
                field.stringValue = caption;
                field.textColor = color(item.foreground);
                field.drawsBackground = YES;
                field.backgroundColor = color(item.background);
            }
        }
    }
};
}

int open(const std::string& title, int width, int height, const std::function<void(Window&)>& opened) {
    @autoreleasepool {
        if (![NSThread isMainThread]) return 1;
        NSApplication* app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        [app finishLaunching];
        auto style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                     NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
        NSWindow* handle = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0,
            std::max(1, width), std::max(1, height)) styleMask:style
            backing:NSBackingStoreBuffered defer:NO];
        if (!handle) return 1;
        handle.releasedWhenClosed = NO;
        XNCloseDelegate* delegate = [XNCloseDelegate new];
        handle.delegate = delegate;
        AppKitWindow window(handle);
        window.setTitle(title);
        [handle center];
        [handle makeKeyAndOrderFront:nil];
        if (opened) opened(window);
        while (!delegate.closed) {
            @autoreleasepool {
                NSEvent* event = [app nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate distantFuture]
                    inMode:NSDefaultRunLoopMode dequeue:YES];
                if (event) [app sendEvent:event];
                [app updateWindows];
            }
        }
        return 0;
    }
}
}
