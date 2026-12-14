#import <AppKit/AppKit.h>
int galleryProbe();
int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        __block int step=0;
        __block bool verified=false;
        __block int phase=0;
        __block NSView* table=nil;
        __block bool traversed=false;
        auto* next=[NSTimer scheduledTimerWithTimeInterval:.05 repeats:YES block:^(NSTimer* t) {
            NSMenu* menu=[NSApp.mainMenu itemWithTitle:@"Test"].submenu;
            if (!menu || step==3) return;
            if (step==2) {
                // AppKit may still be switching away from the closed modal dialog.
                NSWindow* main=nil;
                for (NSWindow* w in NSApp.windows) if ([w.title isEqual:@"Renamed"] && w.visible) main=w;
                if (!main) return;
                auto send=[&](unsigned short code,NSString* chars,NSEventModifierFlags flags) {
                    auto* event=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:flags
                        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:main.windowNumber context:nil
                        characters:chars charactersIgnoringModifiers:chars isARepeat:NO keyCode:code];
                    [NSApp postEvent:event atStart:NO];
                };
                NSLog(@"cell phase=%d responder=%@ children=%@",phase,main.firstResponder,table.subviews);
                switch (phase++) {
                case 0:
                    [main makeKeyAndOrderFront:nil];
                    if ([main.firstResponder isKindOfClass:NSClassFromString(@"XNRowCollection")])
                        table=(NSView*)main.firstResponder;
                    send(120,@"\uf705",NSEventModifierFlagFunction);return;
                case 1:
                    if ([main.firstResponder isKindOfClass:NSTextView.class]) {
                        NSTextView* editor=(NSTextView*)main.firstResponder;
                        [editor insertText:@"InlineDocument" replacementRange:NSMakeRange(0,editor.string.length)];
                    }
                    send(48,@"\t",0);return;
                case 2:
                    for (NSView* v in table.subviews) if ([v isKindOfClass:NSPopUpButton.class]) traversed=true;
                    send(48,@"\u0019",NSEventModifierFlagShift);return;
                case 3:
                    traversed=traversed && [main.firstResponder isKindOfClass:NSTextView.class];
                    send(36,@"\r",0);return;
                default:
                    [t invalidate];
                }
            }
            ++step;
            [menu performActionForItemAtIndex:0];
        }];
        auto* dialog=[NSTimer timerWithTimeInterval:.05 repeats:YES block:^(NSTimer* t) {
            NSWindow* w=NSApp.modalWindow;
            if (![w.firstResponder isKindOfClass:NSTextView.class]) return;
            auto* field=(NSTextView*)w.firstResponder;
            if (step==3) {
                NSLog(@"saved value=%@ traversed=%d",field.string,traversed);
                verified=traversed && [field.string isEqual:@"InlineDocument"];
            }
            else [field insertText:step==1 ? @"AddedDocument" : @"RenamedDocument" replacementRange:NSMakeRange(0,field.string.length)];
            for (NSView* c in w.contentView.subviews)
                if ([c isKindOfClass:NSButton.class] && [((NSButton*)c).title isEqual:(step==3 ? @"Отмена" : @"Сохранить")]) {
                    [(NSButton*)c performClick:nil]; return;
                }
        }];
        [NSRunLoop.currentRunLoop addTimer:dialog forMode:NSModalPanelRunLoopMode];
        int rc=galleryProbe(); [next invalidate]; [dialog invalidate]; return rc || !verified;
    }
}
