#import <AppKit/AppKit.h>
#include <cstdlib>
int runExample();

namespace {
void require(bool ok,NSString* why) {
    if (!ok) { NSLog(@"Hierarchy failed: %@",why); std::exit(1); }
}
NSView* treeIn(NSView* root) {
    if ([root isKindOfClass:NSClassFromString(@"XNRowCollection")]) return root;
    for (NSView* v in root.subviews) if (auto* found=treeIn(v)) return found;
    return nil;
}
void gesture(NSView* view,NSPoint start,NSPoint end,NSEventModifierFlags flags=0) {
    auto mouse=[&](NSEventType type,NSPoint p) {
        return [NSEvent mouseEventWithType:type location:[view convertPoint:p toView:nil]
            modifierFlags:flags timestamp:NSProcessInfo.processInfo.systemUptime
            windowNumber:view.window.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
    };
    [view mouseDown:mouse(NSEventTypeLeftMouseDown,start)];
    if (!NSEqualPoints(start,end)) [view mouseDragged:mouse(NSEventTypeLeftMouseDragged,end)];
    [view mouseUp:mouse(NSEventTypeLeftMouseUp,end)];
}
NSPoint row(int i) { return NSMakePoint(105,11+22*i); }
void click(NSView* view,int i,NSEventModifierFlags flags=0) { gesture(view,row(i),row(i),flags); }
void key(NSWindow* w,unsigned short code,NSString* chars) {
    [NSApp postEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:(code==120?NSEventModifierFlagFunction:0) timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:w.windowNumber context:nil characters:chars charactersIgnoringModifiers:chars
        isARepeat:NO keyCode:code] atStart:NO];
}
NSTextView* checkField(NSWindow* w,NSString* name) {
    require([w.firstResponder isKindOfClass:NSTextView.class],@"inline editor");
    auto* text=(NSTextView*)w.firstResponder;
    require([text.string isEqual:name],[NSString stringWithFormat:@"expected %@ got %@",name,text.string]);
    return text;
}
}

int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        __block NSView* tree=nil;
        __block int phase=0;
        __block bool passed=false;
        auto* timer=[NSTimer scheduledTimerWithTimeInterval:.11 repeats:YES block:^(NSTimer* t) {
            if (!tree) {
                for (NSWindow* window in NSApp.windows)
                    if (window.visible && [window.title isEqual:@"XnWidgets"] && (tree=treeIn(window.contentView))) break;
                if (!tree) return;
            }
            NSWindow* w=tree.window;
            switch (phase++) {
            case 0: {
                [w makeKeyAndOrderFront:nil];
                NSPoint tab=NSMakePoint(185,14);
                gesture(w.contentView,tab,tab);
                require(!tree.hiddenOrHasHiddenAncestor,@"hierarchy tab");
                click(tree,1);
                click(tree,2,NSEventModifierFlagCommand);
                gesture(tree,row(1),row(4));
                click(tree,3);
                key(w,120,@"\uf705"); return;
            }
            case 1: {
                auto* field=checkField(w,@"Платформа");
                [field insertText:@"Platform" replacementRange:NSMakeRange(0,field.string.length)];
                key(w,36,@"\r");return;
            }
            case 2: click(tree,4); key(w,120,@"\uf705");return;
            case 3: checkField(w,@"Точка старта"); key(w,53,@"\x1b");return;
            case 4:
                click(tree,3,NSEventModifierFlagShift);
                gesture(tree,row(4),row(0));
                click(tree,1);
                key(w,120,@"\uf705");return;
            case 5: checkField(w,@"Platform");key(w,53,@"\x1b");return;
            case 6: click(tree,2);key(w,120,@"\uf705");return;
            case 7: checkField(w,@"Точка старта");key(w,53,@"\x1b");return;
            default:
                [t invalidate];passed=true;[w performClose:nil];
            }
        }];
        int rc=runExample();
        [timer invalidate];
        return rc || !passed;
    }
}
