#import <AppKit/AppKit.h>
#include "desktop_host.hpp"
#include <algorithm>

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
- (void)resizeSubviewsWithOldSize:(NSSize)oldSize {
    for (NSView* view in self.subviews) {
        NSRect frame = view.frame;
        frame.size.width = std::max<CGFloat>(1, self.bounds.size.width - 2 * frame.origin.x);
        view.frame = frame;
    }
}
- (void)pressed:(NSButton*)sender {
    if (owner && owner->activate) owner->activate(static_cast<int>(sender.tag));
}
@end

namespace xn::desktop {
namespace {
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
    void present(const Content& model) override {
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
            ctrl.font = [NSFont systemFontOfSize:model.fontSize];
            ctrl.frame = NSMakeRect(model.padding, item.top,
                std::max<CGFloat>(1, content.bounds.size.width - 2 * model.padding), item.height);
            if (item.button) {
                NSButton* button = (NSButton*)ctrl;
                button.bezelColor = color(item.background);
                button.attributedTitle = [[NSAttributedString alloc] initWithString:caption
                    attributes:@{NSForegroundColorAttributeName: color(item.foreground),
                                 NSFontAttributeName: ctrl.font}];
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
