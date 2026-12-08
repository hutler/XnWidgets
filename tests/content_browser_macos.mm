#import <AppKit/AppKit.h>
#include <cstdio>
int runExample();
namespace {
NSView* tiles(NSView* parent) {
    if ([parent isKindOfClass:NSClassFromString(@"XNTileView")]) return parent;
    for (NSView* child in parent.subviews) if (auto* tile=tiles(child)) return tile;
    return nil;
}
NSButton* refresh(NSView* parent) {
    if ([parent isKindOfClass:NSButton.class] && [((NSButton*)parent).title isEqual:@"Обновить список"])
        return (NSButton*)parent;
    for (NSView* child in parent.subviews) if (auto* button=refresh(child)) return button;
    return nil;
}
void click(NSView* tile,int y,int count) {
    auto p=[tile convertPoint:NSMakePoint(24,y) toView:nil];
    [tile mouseDown:[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:p modifierFlags:0
        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:tile.window.windowNumber context:nil
        eventNumber:0 clickCount:count pressure:1]];
}
void key(NSView* tile,unichar c) {
    NSString* s=[NSString stringWithCharacters:&c length:1];
    [tile keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
        timestamp:0 windowNumber:tile.window.windowNumber context:nil characters:s charactersIgnoringModifiers:s
        isARepeat:NO keyCode:0]];
}
}
int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        __block bool passed=false;
        auto* timer=[NSTimer scheduledTimerWithTimeInterval:0.1 repeats:YES block:^(NSTimer* t) {
            for (NSWindow* w in NSApp.windows) {
                if (![w.title isEqual:@"Content Browser"] || !w.visible) continue;
                [t invalidate];
                auto* tile=tiles(w.contentView);
                auto* button=refresh(w.contentView);
                [w setContentSize:NSMakeSize(610,600)];
                [w displayIfNeeded];
                click(tile,148,1); key(tile,NSCarriageReturnCharacter);
                bool wide=[w.title isEqual:@"Sandstone — Content Browser"];
                [w setContentSize:NSMakeSize(340,600)];
                [w displayIfNeeded];
                click(tile,148,1); [button performClick:nil]; key(tile,NSCarriageReturnCharacter);
                bool kept=[w.title isEqual:@"Steel — Content Browser"];
                key(tile,NSHomeFunctionKey); click(tile,20,2);
                passed=wide && kept && [w.title isEqual:@"Arch — Content Browser"];
                if (!passed) NSLog(@"Tiles wide=%d kept=%d title=%@",wide,kept,w.title);
                [w performClose:nil]; break;
            }
        }];
        int result=runExample();
        [timer invalidate];
        return result || !passed;
    }
}
