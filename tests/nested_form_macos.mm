#import <AppKit/AppKit.h>
int runExample();
namespace {
NSTextView* editor(NSView* parent) {
    if ([parent isKindOfClass:NSTextView.class]) return (NSTextView*)parent;
    for (NSView* child in parent.subviews) if (auto* text=editor(child)) return text;
    return nil;
}
bool tab(NSWindow* window,bool back,NSView* expected) {
    [window sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:back ? NSEventModifierFlagShift : 0 timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:window.windowNumber context:nil characters:back ? @"\x19" : @"\t"
        charactersIgnoringModifiers:@"\t" isARepeat:NO keyCode:48]];
    if (window.firstResponder==expected) return true;
    NSLog(@"%@ expected %@, got %@",back ? @"Shift+Tab" : @"Tab",expected,window.firstResponder);
    return false;
}
}
int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        __block bool passed=false;
        auto* timer=[NSTimer scheduledTimerWithTimeInterval:.05 repeats:YES block:^(NSTimer* t) {
            for (NSWindow* w in NSApp.windows) if ([w.title isEqual:@"Nested form"] && w.visible) {
                [t invalidate];
                NSArray<NSView*>* controls=w.contentView.subviews;
                if (controls.count==6) {
                    NSView *a=controls[1], *b=controls[3], *p=controls[4], *c=controls[5];
                    auto *name=editor(a), *folder=editor(b);
                    auto oldA=a.frame, oldB=b.frame, oldC=c.frame;
                    bool focus=w.firstResponder==name && tab(w,false,folder);
                    [w setContentSize:NSMakeSize(400,NSHeight(w.contentView.bounds))];
                    bool layout=NSMinX(a.frame)==NSMinX(oldA) && NSWidth(a.frame)<NSWidth(oldA) &&
                        NSMinX(b.frame)<NSMinX(oldB) && NSMaxX(b.frame)<NSMaxX(oldB) &&
                        NSMinY(a.frame)==NSMinY(b.frame) && NSMaxX(a.frame)<NSMinX(b.frame) &&
                        NSMaxY(b.frame)<NSMinY(p.frame) && NSMinX(p.frame)==NSMinX(a.frame) &&
                        NSMaxX(c.frame)==NSMaxX(b.frame) && NSWidth(c.frame)==NSWidth(oldC) && NSMinY(c.frame)==NSMinY(p.frame);
                    passed=layout && focus && w.firstResponder==folder &&
                        tab(w,false,p) && tab(w,false,c) && tab(w,false,name) &&
                        tab(w,true,c) && tab(w,true,p) && tab(w,true,folder) && tab(w,true,name);
                    if (!passed) NSLog(@"layout=%d focus=%d frames %@ %@ %@ %@",layout,focus,NSStringFromRect(a.frame),
                                      NSStringFromRect(b.frame),NSStringFromRect(p.frame),NSStringFromRect(c.frame));
                }
                [w performClose:nil]; break;
            }
        }];
        int rc=runExample();
        [timer invalidate];
        return rc || !passed;
    }
}
