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
            passed=cancel && save && color && [w.firstResponder isKindOfClass:NSTextView.class];
            [w close];
        }];
        int rc=dialogProbe();
        [timer invalidate];
        return rc || !passed;
    }
}
