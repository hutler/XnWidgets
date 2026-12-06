#import <AppKit/AppKit.h>
#include "workspace_desktop_host.hpp"
#include <algorithm>
#include <map>
#include <cmath>

namespace {
using namespace xn;
using namespace xn::dock::detail;
NSString* nsText(const std::wstring& text) {
    return [[NSString alloc] initWithBytes:text.data() length:text.size()*sizeof(wchar_t)
                                  encoding:NSUTF32LittleEndianStringEncoding] ?: @"";
}
}
@interface XNWorkspaceView : NSView <NSWindowDelegate> {
@public
    DesktopEvents* events;
    int host;
    std::vector<DesktopTab> headers;
}
@end
@implementation XNWorkspaceView
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (void)drawRect:(NSRect)dirty {
    [[NSColor windowBackgroundColor] setFill]; NSRectFill(dirty);
    for (const auto& tab:headers) {
        const auto r=tab.bounds;
        NSRect rect=NSMakeRect(r.x,r.y,r.w,r.h);
        [(tab.active ? NSColor.selectedControlColor : NSColor.controlBackgroundColor) setFill];
        NSRectFill(rect);
        [nsText(tab.title) drawInRect:NSInsetRect(rect,5,4) withAttributes:@{NSForegroundColorAttributeName:NSColor.labelColor}];
    }
}
- (void)mouseDown:(NSEvent*)e {
    [self.window makeFirstResponder:self];
    auto p=[self convertPoint:e.locationInWindow fromView:nil];
    if (events && events->press) events->press(host,{int(p.x),int(p.y)});
}
- (void)mouseUp:(NSEvent*)e {
    auto p=[self.window convertPointToScreen:e.locationInWindow];
    if (events && events->release) events->release({int(p.x),int(p.y)});
}
- (void)cancelOperation:(id)sender { if (events && events->cancel) events->cancel(); }
- (BOOL)windowShouldClose:(id)sender {
    if (events && events->close) events->close(host);
    return NO;
}
- (void)windowDidResize:(NSNotification*)notification { if (events && events->resized) events->resized(host); }
@end

namespace xn::dock::detail {
namespace {
class AppKitHost final : public DesktopHost {
    std::map<int,NSWindow*> hosts_;
    std::map<PanelId,NSView*> children_;
    XNWorkspaceView* root(int id) const { return (XNWorkspaceView*)hosts_.at(id).contentView; }
public:
    bool createHost(int id,const std::wstring& title) override {
        const auto style=NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable;
        auto* window=[[NSWindow alloc] initWithContentRect:NSMakeRect(70+(id%6)*35,80+(id%6)*32,760,520)
            styleMask:style backing:NSBackingStoreBuffered defer:NO];
        if (!window) return false;
        window.releasedWhenClosed=NO; window.title=nsText(title);
        auto* view=[[XNWorkspaceView alloc] initWithFrame:window.contentView.bounds];
        view->host=id; view->events=&events; window.contentView=view; window.delegate=view;
        hosts_[id]=window; return true;
    }
    void destroyHost(int id) override {
        auto* window=hosts_.at(id);
        root(id)->events=nullptr; window.delegate=nil; [window close]; hosts_.erase(id);
    }
    void showHost(int id,bool shown) override {
        auto* w=hosts_.at(id);
        if (shown && !w.visible && !w.miniaturized) [w orderFront:nil];
        if (!shown && w.visible) [w orderOut:nil];
    }
    Rect bounds(int id) const override {
        auto size=root(id).bounds.size; return {0,0,int(size.width),int(size.height)};
    }
    Point fromScreen(int id,Point screen) const override {
        auto p=[hosts_.at(id) convertPointFromScreen:NSMakePoint(screen.x,screen.y)];
        p=[root(id) convertPoint:p fromView:nil]; return {int(p.x),int(p.y)};
    }
    int hostAt(Point screen) const override {
        const auto number=[NSWindow windowNumberAtPoint:NSMakePoint(screen.x,screen.y) belowWindowWithWindowNumber:0];
        for (const auto& entry:hosts_) if (entry.second.windowNumber==number) return entry.first;
        return 0;
    }
    void tabs(int id,const std::vector<DesktopTab>& tabs) override {
        auto* view=root(id); view->headers=tabs; view.needsDisplay=YES;
    }
    bool createChild(PanelId panel,int host) override {
        auto* view=[[NSView alloc] initWithFrame:NSZeroRect];
        if (!view) return false;
        view.hidden=YES;
        [root(host) addSubview:view]; children_[panel]=view; return true;
    }
    void place(PanelId panel,int host,Rect r,bool show) override {
        auto* view=children_.at(panel); auto* parent=root(host);
        if (view.superview!=parent) { [view removeFromSuperview]; [parent addSubview:view]; }
        if (show) view.frame=NSMakeRect(r.x,r.y,r.w,r.h);
        view.hidden=!show || r.w<=0 || r.h<=0;
    }
    NativeViewport state(PanelId panel) const override {
        auto* view=children_.at(panel);
        auto size=[view convertRectToBacking:view.bounds].size;
        return {{NativeBackend::appKit,(__bridge void*)view},int(std::lround(size.width)),int(std::lround(size.height)),
                view.window.backingScaleFactor,!view.hiddenOrHasHiddenAncestor && view.window.visible &&
                !view.window.miniaturized && size.width>0 && size.height>0};
    }
    void destroyChild(PanelId id) override { [children_.at(id) removeFromSuperview]; children_.erase(id); }
    void dispatchUntil(std::chrono::steady_clock::time_point deadline) override {
        using namespace std::chrono;
        while (steady_clock::now()<deadline) {
            @autoreleasepool {
                NSDate* until=[NSDate dateWithTimeIntervalSinceNow:duration<double>(deadline-steady_clock::now()).count()];
                auto* e=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:until inMode:NSDefaultRunLoopMode dequeue:YES];
                if (!e) break;
                [NSApp sendEvent:e]; [NSApp updateWindows];
            }
        }
    }
};
}
std::unique_ptr<DesktopHost> openDesktopHost() {
    if (![NSThread isMainThread]) return {};
    auto* app=[NSApplication sharedApplication];
    [app setActivationPolicy:NSApplicationActivationPolicyRegular]; [app finishLaunching];
    return std::make_unique<AppKitHost>();
}
}
