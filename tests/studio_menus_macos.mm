#import <AppKit/AppKit.h>
#include <cstdio>

int runExample();
namespace {
NSView* find(NSView* parent,Class type,NSString* title=nil) {
    if (parent.hiddenOrHasHiddenAncestor) return nil;
    if ([parent isKindOfClass:type] && (!title || [((NSButton*)parent).title isEqual:title])) return parent;
    for (NSView* child in parent.subviews) if (auto* found=find(child,type,title)) return found;
    return nil;
}
void rightClick(NSView* tile) {
    auto point=[tile convertPoint:NSMakePoint(20,20) toView:nil];
    [tile rightMouseDown:[NSEvent mouseEventWithType:NSEventTypeRightMouseDown location:point modifierFlags:0
        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:tile.window.windowNumber context:nil
        eventNumber:1 clickCount:1 pressure:1]];
}
bool track(NSView* owner,void (^open)(),NSArray<NSNumber*>* keys,NSString* first) {
    __block NSMenu* popup=nil;
    __block bool recognized=false, timeout=false;
    __block NSUInteger step=0;
    id observer=[NSNotificationCenter.defaultCenter addObserverForName:NSMenuDidBeginTrackingNotification
        object:nil queue:nil usingBlock:^(NSNotification* note) {
            NSMenu* menu=note.object;
            if (!popup && [[menu itemAtIndex:0].title isEqual:first]) { popup=menu; recognized=true; }
        }];
    auto* timer=[NSTimer timerWithTimeInterval:.11 repeats:YES block:^(NSTimer* t) {
        if (step>=keys.count+10) {
            [t invalidate]; timeout=true; [popup cancelTrackingWithoutAnimation]; return;
        }
        if (step<keys.count) {
            const unichar ch=[keys[step] unsignedShortValue];
            NSLog(@"Sending %u, highlighted %@ / %@",unsigned(ch),popup.highlightedItem.title,popup.highlightedItem.submenu.highlightedItem.title);
            NSString* chars=[NSString stringWithCharacters:&ch length:1];
            unsigned short code=ch==NSDownArrowFunctionKey ? 125 : ch==NSRightArrowFunctionKey ? 124 : ch==27 ? 53 : ch=='t' ? 17 : ch=='n' ? 45 : 36;
            [NSApp postEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
                timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:owner.window.windowNumber context:nil
                characters:chars charactersIgnoringModifiers:chars isARepeat:NO keyCode:code] atStart:NO];
        }
        ++step;
    }];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSEventTrackingRunLoopMode];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
    open();
    [timer invalidate];
    [NSNotificationCenter.defaultCenter removeObserver:observer];
    NSLog(@"menu %@ recognized=%d timedOut=%d steps=%lu",first,recognized,timeout,(unsigned long)step);
    return recognized && !timeout;
}
bool check(NSWindow* w) {
    auto* bar=NSApp.mainMenu;
    auto i=[bar indexOfItemWithTitle:@"File"];
    NSLog(@"Bar %@",[bar.itemArray valueForKey:@"title"]);
    if (i<0 || i+3>=bar.numberOfItems || ![[bar itemAtIndex:i+1].title isEqual:@"Edit"] ||
        ![[bar itemAtIndex:i+2].title isEqual:@"Tools"] || ![[bar itemAtIndex:i+3].title isEqual:@"View"]) return false;
    auto* view=[bar itemAtIndex:i+3].submenu;
    [view update];
    [view performActionForItemAtIndex:0]; [view update];
    if ([view itemAtIndex:0].state!=NSControlStateValueOff) return false;
    [view performActionForItemAtIndex:2];
    auto* tile=find(w.contentView,NSClassFromString(@"XNTileView"));
    if (!tile) { NSLog(@"Missing browser tiles"); return false; }
    bool picked=track(tile,^{rightClick(tile);},@[@('n'),@(NSRightArrowFunctionKey),@('t'),@13],@"New Asset");
    NSLog(@"After keyboard selection: %@",w.title);
    if (!picked || ![w.title containsString:@"Texture 301"]) return false;
    auto* initial=[w.title copy];
    if (!track(tile,^{rightClick(tile);},@[@('n'),@(NSRightArrowFunctionKey),@27],@"New Asset") ||
        ![w.title isEqual:initial]) return false;
    auto* tools=[bar itemAtIndex:i+2].submenu;
    [tools update]; [tools performActionForItemAtIndex:0]; [tools update];
    if ([tools itemAtIndex:0].state!=NSControlStateValueOn) { NSLog(@"Missing Tools checkmark"); return false; }
    [tools performActionForItemAtIndex:1];
    if (tile.window==w) { NSLog(@"Browser still attached"); return false; }
    [tile.window makeKeyAndOrderFront:nil];
    auto* button=(NSButton*)find(tile.window.contentView,NSButton.class,@"Tools");
    if (!button || !track(button,^{[button performClick:nil];},@[@27],@"Large Tiles")) return false;
    auto* texture=(NSButton*)find(tile.window.contentView,NSButton.class,@"Texture");
    [texture performClick:nil];
    if (![w.title containsString:@"Texture 302"]) return false;
    auto* field=(NSTextView*)find(tile.window.contentView,NSClassFromString(@"XNFormText"));
    if (!field || ![tile.window makeFirstResponder:field]) return false;
    [field insertText:@"t" replacementRange:NSMakeRange(NSNotFound,0)];
    [NSApp postEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:NSEventModifierFlagCommand timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:tile.window.windowNumber context:nil characters:@"t" charactersIgnoringModifiers:@"t"
        isARepeat:NO keyCode:17] atStart:NO];
    return true;
}
}
int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        __block bool passed=false;
        auto* timer=[NSTimer scheduledTimerWithTimeInterval:.08 repeats:YES block:^(NSTimer* t) {
            for (NSWindow* w in NSApp.windows) if ([w.title isEqual:@"Studio Menus"] && w.visible) {
                [t invalidate];
                if (!check(w)) { [w performClose:nil]; break; }
                // Return control to the real workspace event loop for Command+T.
                [NSTimer scheduledTimerWithTimeInterval:.25 repeats:NO block:^(NSTimer*) {
                    passed=[w.title containsString:@"t 303"];
                    NSLog(@"After Command+T: %@",w.title);
                    [w performClose:nil];
                }];
                break;
            }
        }];
        int rc=runExample(); [timer invalidate];
        return rc || !passed;
    }
}
