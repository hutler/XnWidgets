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
void mouse(NSView* tile,NSEventType type,int x,int y,NSEventModifierFlags flags=0,int count=1) {
    auto p=[tile convertPoint:NSMakePoint(x,y) toView:nil];
    auto* event=[NSEvent mouseEventWithType:type location:p modifierFlags:flags
        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:tile.window.windowNumber context:nil
        eventNumber:0 clickCount:count pressure:1];
    switch(type) {
    case NSEventTypeLeftMouseDown: [tile mouseDown:event]; break;
    case NSEventTypeLeftMouseUp: [tile mouseUp:event]; break;
    case NSEventTypeLeftMouseDragged: [tile mouseDragged:event]; break;
    default: break;
    }
}
void click(NSView* tile,int y,int count,int x=24,NSEventModifierFlags flags=0) {
    mouse(tile,NSEventTypeLeftMouseDown,x,y,flags,count);
    mouse(tile,NSEventTypeLeftMouseUp,x,y,flags,count);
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
                bool activated=[w.title isEqual:@"Arch — Content Browser"];
                [w setContentSize:NSMakeSize(610,850)];
                [w displayIfNeeded];
                [button performClick:nil];
                click(tile,20,1,160); click(tile,20,1,430,NSEventModifierFlagShift);
                click(tile,20,1,300,NSEventModifierFlagCommand);
                [button performClick:nil];
                mouse(tile,NSEventTypeLeftMouseDown,24,492);
                mouse(tile,NSEventTypeLeftMouseDragged,24,20);
                mouse(tile,NSEventTypeLeftMouseUp,24,20);
                bool group=[w.title isEqual:@"Crate, Oak → Arch — Content Browser"];
                key(tile,NSHomeFunctionKey); key(tile,NSCarriageReturnCharacter);
                passed=wide && kept && activated && group && [w.title isEqual:@"Crate — Content Browser"];
                if (!passed) NSLog(@"Tiles wide=%d kept=%d group=%d title=%@",wide,kept,group,w.title);
                [w performClose:nil]; break;
            }
        }];
        int result=runExample();
        [timer invalidate];
        return result || !passed;
    }
}
