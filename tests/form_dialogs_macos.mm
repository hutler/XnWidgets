#import <AppKit/AppKit.h>
int dialogProbe();
namespace {
NSMenu* editMenu() { return [NSApp.mainMenu itemWithTitle:@"Edit"].submenu; }
bool choose(NSString* title) {
    auto* menu=editMenu();
    auto i=[menu indexOfItemWithTitle:title];
    if (!menu || i<0) return false;
    [menu performActionForItemAtIndex:i];
    return true;
}
void finishModal(NSString* title,bool accept,NSString* draft) {
    auto* timer=[NSTimer timerWithTimeInterval:.04 repeats:YES block:^(NSTimer* t) {
        auto* w=NSApp.modalWindow;
        if (![w.title isEqual:title]) return;
        [t invalidate];
        if (draft && [w.firstResponder isKindOfClass:NSTextView.class]) {
            auto* field=(NSTextView*)w.firstResponder;
            [field insertText:draft replacementRange:NSMakeRange(0,field.string.length)];
        }
        for (NSView* c in w.contentView.subviews)
            if ([c isKindOfClass:NSButton.class] && [((NSButton*)c).title isEqual:accept ? @"OK" : @"Cancel"]) {
                [(NSButton*)c performClick:nil]; return;
            }
        [w close];
    }];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
}
}
int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        __block bool passed=false;
        auto* timer=[NSTimer scheduledTimerWithTimeInterval:.05 repeats:YES block:^(NSTimer* t) {
            NSWindow* w=nil;
            for (NSWindow* candidate in NSApp.windows) if ([candidate.title isEqual:@"Form commands"]) w=candidate;
            if (!w) return;
            [t invalidate];
            finishModal(@"Edit value",false,@"draft");
            bool cancel=choose(@"Edit value") && [w.title isEqual:@"0 unchanged"];
            finishModal(@"Edit value",true,@"saved");
            bool save=choose(@"Edit value") && [w.title isEqual:@"17 saved"];
            finishModal(@"Color",true,nil);
            bool color=choose(@"Color") && [w.title isEqual:@"#123456"];
            bool focus=[w.firstResponder isKindOfClass:NSTextView.class] && choose(@"Focus list");
            auto* enter=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
                timestamp:0 windowNumber:w.windowNumber context:nil characters:@"\r"
                charactersIgnoringModifiers:@"\r" isARepeat:NO keyCode:36];
            bool keyboard=focus && [w.contentView performKeyEquivalent:enter] && [w.title isEqual:@"Activated 1 row 0"];
            if (keyboard && [w.firstResponder isKindOfClass:NSView.class]) {
                auto* list=(NSView*)w.firstResponder;
                auto p=[list convertPoint:NSMakePoint(40,33) toView:nil];
                for (int click=1;click<=2;++click) {
                    [list mouseDown:[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:p modifierFlags:0
                        timestamp:0 windowNumber:w.windowNumber context:nil eventNumber:click clickCount:click pressure:1]];
                    [list mouseUp:[NSEvent mouseEventWithType:NSEventTypeLeftMouseUp location:p modifierFlags:0
                        timestamp:0 windowNumber:w.windowNumber context:nil eventNumber:click clickCount:click pressure:0]];
                }
            }
            passed=cancel && save && color && keyboard && [w.title isEqual:@"Activated 2 row 1"];
            if (!passed) NSLog(@"form probe title=%@ cancel=%d save=%d color=%d keyboard=%d",w.title,cancel,save,color,keyboard);
            [w close];
        }];
        int rc=dialogProbe();
        [timer invalidate];
        return rc || !passed;
    }
}
