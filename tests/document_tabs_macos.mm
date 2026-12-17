#import <AppKit/AppKit.h>
#include <cstdlib>

int runExample();

namespace {
void require(bool ok,NSString* why) {
    if (!ok) { NSLog(@"Document tabs failed: %@",why); std::exit(1); }
}
NSView* find(NSView* parent,Class kind,NSString* title=nil) {
    if (parent.hiddenOrHasHiddenAncestor) return nil;
    if ([parent isKindOfClass:kind] && (!title || [((NSButton*)parent).title isEqual:title])) return parent;
    for (NSView* v in parent.subviews) if (auto* found=find(v,kind,title)) return found;
    return nil;
}
void drag(NSWindow* w,int from,int to) {
    NSView* root=w.contentView;
    auto mouse=[&](NSEventType type,int x) {
        auto at=[root convertPoint:NSMakePoint(x,14) toView:nil];
        return [NSEvent mouseEventWithType:type location:at modifierFlags:0
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:w.windowNumber
            context:nil eventNumber:1 clickCount:1 pressure:1];
    };
    [root mouseDown:mouse(NSEventTypeLeftMouseDown,from)];
    if (from!=to) [root mouseDragged:mouse(NSEventTypeLeftMouseDragged,to)];
    [root mouseUp:mouse(NSEventTypeLeftMouseUp,to)];
}
void confirm(NSWindow* w,NSString* button) {
    __block bool clicked=false;
    auto* timer=[NSTimer timerWithTimeInterval:.06 repeats:NO block:^(NSTimer*) {
        NSWindow* dialog=NSApp.modalWindow;
        require([dialog.title isEqual:@"Закрыть «Сцена»?"],@"wrong document");
        auto* action=(NSButton*)find(dialog.contentView,NSButton.class,button);
        require(action!=nil,button);
        clicked=true;
        [action performClick:nil];
    }];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
    const int closeX=(int(w.contentView.bounds.size.width)-10)/6*3-14;
    drag(w,closeX,closeX);
    [timer invalidate];
    require(clicked,@"confirmation did not open");
}
void check(NSWindow* w) {
    [w makeKeyAndOrderFront:nil];
    auto* text=(NSTextView*)find(w.contentView,NSTextView.class);
    require(text && [w makeFirstResponder:text],@"focus");
    [text insertText:@"abcdef" replacementRange:NSMakeRange(0,text.string.length)];
    text.selectedRange=NSMakeRange(2,2);
    drag(w,315,38);
    drag(w,175,315);
    require(w.firstResponder==text && !text.hiddenOrHasHiddenAncestor,@"background drag");
    confirm(w,@"Отмена");
    require(w.firstResponder==text && !text.hiddenOrHasHiddenAncestor &&
            [text.string isEqual:@"abcdef"] && NSEqualRanges(text.selectedRange,NSMakeRange(2,2)),@"cancel");
    [text insertText:@"X" replacementRange:NSMakeRange(NSNotFound,0)];
    require([text.string isEqual:@"abXef"],@"resume typing");
    confirm(w,@"Сохранить");
    require(text.hiddenOrHasHiddenAncestor,@"close");
}
}
int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        __block bool passed=false;
        auto* timer=[NSTimer scheduledTimerWithTimeInterval:.1 repeats:YES block:^(NSTimer* t) {
            for (NSWindow* w in NSApp.windows) if ([w.title isEqual:@"XnDocumentTabs"] && w.visible) {
                [t invalidate];
                check(w);
                passed=true;
                [w performClose:nil];
                break;
            }
        }];
        int rc=runExample();
        [timer invalidate];
        return rc || !passed;
    }
}
