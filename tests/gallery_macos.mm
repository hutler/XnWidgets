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
                // Dispatch a clipboard sequence before the next timer tick can read or replace it.
                const bool clipboardPhase=phase>=4;
                auto send=[&](unsigned short code,NSString* chars,NSEventModifierFlags flags) {
                    auto* event=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:flags
                        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:main.windowNumber context:nil
                        characters:chars charactersIgnoringModifiers:chars isARepeat:NO keyCode:code];
                    if (clipboardPhase) [NSApp sendEvent:event];
                    else [NSApp postEvent:event atStart:NO];
                };
                NSLog(@"cell phase=%d responder=%@ children=%@",phase,main.firstResponder,table.subviews);
                auto* clipboard=NSPasteboard.generalPasteboard;
                auto expect=^(NSString* text) {
                    auto* got=[clipboard stringForType:NSPasteboardTypeString];
                    if (![got isEqual:text]) { NSLog(@"TSV mismatch at phase %d",phase); traversed=false; }
                };
                NSString* original=@"Документ 1\tЧерновик\r\nДокумент 2\tГотов";
                NSString* valid=@"Alpha\tГотов\r\nBeta\tЧерновик";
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
                case 4:
                    // Only the disposable runner should replace an existing user clipboard.
                    if (!getenv("GITHUB_ACTIONS") && clipboard.pasteboardItems.count) { [t invalidate];break; }
                    send(115,@"\uf729",NSEventModifierFlagFunction);
                    send(123,@"\uf702",NSEventModifierFlagFunction);
                    send(123,@"\uf702",NSEventModifierFlagFunction);
                    send(124,@"\uf703",NSEventModifierFlagFunction);
                    send(124,@"\uf703",NSEventModifierFlagShift|NSEventModifierFlagFunction);
                    send(125,@"\uf701",NSEventModifierFlagShift|NSEventModifierFlagFunction);
                    [clipboard clearContents];
                    send(8,@"c",NSEventModifierFlagCommand);return;
                case 5:
                    expect(original);
                    [clipboard clearContents];
                    [clipboard setString:@"Alpha\tГотов\nBeta\tUnknown" forType:NSPasteboardTypeString];
                    send(9,@"v",NSEventModifierFlagCommand);
                    [clipboard clearContents];
                    send(8,@"c",NSEventModifierFlagCommand);return;
                case 6:
                    expect(original);
                    [clipboard clearContents];
                    [clipboard setString:valid forType:NSPasteboardTypeString];
                    send(9,@"v",NSEventModifierFlagCommand);
                    [clipboard clearContents];
                    send(8,@"c",NSEventModifierFlagCommand);return;
                default:
                    expect(valid);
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
