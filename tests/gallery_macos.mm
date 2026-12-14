#import <AppKit/AppKit.h>
int galleryProbe();
int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        __block int step=0;
        __block bool verified=false;
        auto* next=[NSTimer scheduledTimerWithTimeInterval:.05 repeats:YES block:^(NSTimer* t) {
            NSMenu* menu=[NSApp.mainMenu itemWithTitle:@"Test"].submenu;
            if (!menu || step==3) return;
            ++step;
            if (step==3) {
                [t invalidate];
                NSWindow* main=NSApp.keyWindow;
                auto key=[&](unsigned short code,NSString* chars,NSEventModifierFlags flags) {
                    return [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:flags
                        timestamp:0 windowNumber:main.windowNumber context:nil characters:chars
                        charactersIgnoringModifiers:chars isARepeat:NO keyCode:code];
                };
                [main.firstResponder keyDown:key(120,@"\uf705",0)];
                if ([main.firstResponder isKindOfClass:NSTextView.class]) {
                    NSTextView* editor=(NSTextView*)main.firstResponder;
                    [editor insertText:@"InlineDocument" replacementRange:NSMakeRange(0,editor.string.length)];
                    [NSApp sendEvent:key(48,@"\t",0)];
                    [NSApp sendEvent:key(48,@"\t",NSEventModifierFlagShift)];
                    [NSApp sendEvent:key(36,@"\r",0)];
                }
            }
            [menu performActionForItemAtIndex:0];
        }];
        auto* dialog=[NSTimer timerWithTimeInterval:.05 repeats:YES block:^(NSTimer* t) {
            NSWindow* w=NSApp.modalWindow;
            if (![w.firstResponder isKindOfClass:NSTextView.class]) return;
            auto* field=(NSTextView*)w.firstResponder;
            if (step==3) verified=[field.string isEqual:@"InlineDocument"];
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
