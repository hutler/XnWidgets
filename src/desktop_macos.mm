#import <AppKit/AppKit.h>
#include "desktop_host.hpp"
#include <algorithm>

@interface XNCloseDelegate : NSObject <NSWindowDelegate>
@property(nonatomic) BOOL closed;
@end
@implementation XNCloseDelegate
- (void)windowWillClose:(NSNotification*)notification { self.closed = YES; }
@end

namespace xn::desktop {
namespace {
class AppKitWindow final : public Window {
public:
    NSWindow* handle;
    explicit AppKitWindow(NSWindow* window) : handle(window) {}
    void setTitle(const std::string& title) override {
        handle.title = [NSString stringWithUTF8String:title.c_str()] ?: @"";
    }
    void close() override { [handle close]; }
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
