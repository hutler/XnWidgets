#import <AppKit/AppKit.h>
#include <cmath>
int runExample();
namespace {
NSEvent* mouse(NSView* v,NSEventType type,NSPoint windowPoint) {
    return [NSEvent mouseEventWithType:type location:windowPoint modifierFlags:0
        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:v.window.windowNumber
        context:nil eventNumber:1 clickCount:1 pressure:1];
}
void key(NSView* v,unsigned short code,unichar ch) {
    NSString* s=[NSString stringWithCharacters:&ch length:1];
    [v.window sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
        timestamp:0 windowNumber:v.window.windowNumber context:nil characters:s charactersIgnoringModifiers:s isARepeat:NO keyCode:code]];
}
bool exercise(NSView* v,bool across) {
    auto position=[&]{return across ? NSMinX(v.frame) : NSMinY(v.frame);};
    const CGFloat start=position();
    NSPoint from=[v convertPoint:NSMakePoint(NSMidX(v.bounds),NSMidY(v.bounds)) toView:nil];
    NSPoint to=from;
    if (across) to.x+=25; else to.y-=25;
    [v mouseDown:mouse(v,NSEventTypeLeftMouseDown,from)];
    [v mouseDragged:mouse(v,NSEventTypeLeftMouseDragged,to)];
    if (position()!=start+25) return false;
    key(v,53,27);
    [v mouseUp:mouse(v,NSEventTypeLeftMouseUp,to)];
    if (position()!=start) return false;
    key(v,across ? 124 : 125,across ? NSRightArrowFunctionKey : NSDownArrowFunctionKey);
    return position()>start;
}
}
int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        __block bool passed=false;
        auto* timer=[NSTimer scheduledTimerWithTimeInterval:.05 repeats:YES block:^(NSTimer* t) {
            NSWindow* w=NSApp.keyWindow;
            if (!w) for (NSWindow* candidate in NSApp.windows) if (candidate.visible) { w=candidate; break; }
            if (!w) return;
            [t invalidate];
            NSMutableArray<NSView*>* bars=[NSMutableArray array];
            NSButton* reset=nil;
            for (NSView* c in w.contentView.subviews) {
                if ([c isKindOfClass:NSClassFromString(@"XNFormDivider")]) [bars addObject:c];
                if ([c isKindOfClass:NSButton.class]) reset=(NSButton*)c;
            }
            if (bars.count==2 && reset) {
                [w setContentSize:NSMakeSize(900,480)];
                CGFloat x=NSMinX(bars[0].frame),y=NSMinY(bars[1].frame);
                passed=exercise(bars[0],true) && exercise(bars[1],false);
                [reset performClick:nil];
                passed=passed && NSMinX(bars[0].frame)==x && NSMinY(bars[1].frame)==y;
            }
            [w performClose:nil];
        }];
        int rc=runExample();
        [timer invalidate];
        return rc || !passed;
    }
}
