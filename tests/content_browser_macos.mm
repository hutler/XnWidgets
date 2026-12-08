#import <AppKit/AppKit.h>
#include <cstdio>
int runExample();
namespace {
NSView* tiles(NSView* parent) {
    if ([parent isKindOfClass:NSClassFromString(@"XNTileView")]) return parent;
    for (NSView* child in parent.subviews) if (auto* tile=tiles(child)) return tile;
    return nil;
}
NSButton* command(NSView* parent,NSString* title) {
    if ([parent isKindOfClass:NSButton.class] && [((NSButton*)parent).title isEqual:title])
        return (NSButton*)parent;
    for (NSView* child in parent.subviews) if (auto* button=command(child,title)) return button;
    return nil;
}
NSString* selectionStatus(NSView* parent) {
    if ([parent isKindOfClass:NSTextField.class]) return ((NSTextField*)parent).stringValue;
    for (NSView* child in parent.subviews) if (auto* value=selectionStatus(child)) return value;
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
                auto* button=command(w.contentView,@"Обновить список");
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
                [w setContentSize:NSMakeSize(610,600)];
                [w displayIfNeeded];
                [button performClick:nil];
                key(tile,NSHomeFunctionKey);
                click(tile,20,1,160); click(tile,20,1,430,NSEventModifierFlagShift);
                click(tile,20,1,300,NSEventModifierFlagCommand);
                [button performClick:nil];
                NSString* reversed=selectionStatus(w.contentView);
                // Bring both drop participants back to the first row on compact AppKit displays.
                [button performClick:nil];
                mouse(tile,NSEventTypeLeftMouseDown,160,20);
                mouse(tile,NSEventTypeLeftMouseDragged,24,20);
                mouse(tile,NSEventTypeLeftMouseUp,24,20);
                NSString* dropped=[w.title copy];
                bool group=[reversed isEqual:@"Выбрано: 2 · Crate, Oak"] &&
                           [dropped isEqual:@"Oak, Crate → Basalt — Content Browser"];
                key(tile,NSHomeFunctionKey); key(tile,NSCarriageReturnCharacter);
                passed=wide && kept && activated && group && [w.title isEqual:@"Oak — Content Browser"];
                mouse(tile,NSEventTypeLeftMouseDown,136,20);
                mouse(tile,NSEventTypeLeftMouseDragged,300,45);
                mouse(tile,NSEventTypeLeftMouseUp,300,45);
                passed=passed && [selectionStatus(w.contentView) isEqual:@"Выбрано: 2 · Crate, Basalt"];
                mouse(tile,NSEventTypeLeftMouseDown,160,20);
                mouse(tile,NSEventTypeLeftMouseDragged,24,20);
                mouse(tile,NSEventTypeLeftMouseUp,24,20);
                passed=passed && [w.title isEqual:@"Crate, Basalt → Oak — Content Browser"];
                // Third tile is Oak. Reject an existing name, reflow, resume the same field editor.
                click(tile,84,1,300);
                bool selectedOnly=!tile.subviews.count;
                click(tile,84,2,300);
                auto* rename=command(w.contentView,@"Имя");
                auto* field=(NSTextField*)tile.subviews.firstObject;
                auto* editor=(NSTextView*)field.currentEditor;
                void (^check)(BOOL,NSString*)=^(BOOL ok,NSString* step) {
                    if (!ok) {
                        NSLog(@"Rename %@ failed, focus=%@ field=%@ title=%@",step,w.firstResponder,tile.subviews.firstObject,w.title);
                        passed=false;
                    }
                };
                check(selectedOnly && editor && [editor.string isEqual:@"Oak"] &&
                      [w.title isEqual:@"Crate, Basalt → Oak — Content Browser"],@"label double-click starts only rename");
                [editor insertText:@"Crate" replacementRange:editor.selectedRange];
                [editor doCommandBySelector:@selector(insertNewline:)];
                check(field.currentEditor==editor && [editor.string isEqual:@"Crate"] && editor.selectedRange.location==5,@"rejection and caret");
                auto oldY=NSMinY(field.frame);
                [w setContentSize:NSMakeSize(340,600)]; [w displayIfNeeded];
                check(NSMinY(field.frame)>oldY,@"reflow");
                [editor insertText:@"2" replacementRange:editor.selectedRange];
                [editor doCommandBySelector:@selector(insertNewline:)];
                key(tile,NSCarriageReturnCharacter);
                check([w.title isEqual:@"Crate2 — Content Browser"] && !tile.subviews.count,@"commit");
                [rename performClick:nil];
                field=(NSTextField*)tile.subviews.firstObject;
                editor=(NSTextView*)field.currentEditor;
                [editor insertText:@"discard" replacementRange:editor.selectedRange];
                [editor doCommandBySelector:@selector(cancelOperation:)];
                [rename performClick:nil];
                field=(NSTextField*)tile.subviews.firstObject;
                check([field.currentEditor.string isEqual:@"Crate2"],@"Escape");
                [w makeFirstResponder:tile];
                check(!tile.subviews.count,@"focus loss");
                if (!passed) NSLog(@"Tiles wide=%d kept=%d reversed=%@ drop=%@ title=%@ bounds=%@",
                                    wide,kept,reversed,dropped,w.title,NSStringFromRect(tile.bounds));
                [w performClose:nil]; break;
            }
        }];
        int result=runExample();
        [timer invalidate];
        return result || !passed;
    }
}
