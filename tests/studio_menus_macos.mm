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
            if (!popup && [[menu itemAtIndex:0].title isEqual:first]) {
                popup=menu;
                NSMenuItem* item=[menu itemAtIndex:0];
                recognized=item.image.size.width==16 && item.image.representations.count>=2;
                if ([first isEqual:@"New Asset"])
                    recognized=recognized && [item.submenu itemAtIndex:0].image &&
                        [item.submenu itemAtIndex:1].image && [menu itemAtIndex:2].image;
            }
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
void postKey(NSWindow* w,unichar key,unsigned short code,NSEventModifierFlags flags=0) {
    NSString* chars=[NSString stringWithCharacters:&key length:1];
    [NSApp postEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:flags timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:w.windowNumber
        context:nil characters:chars charactersIgnoringModifiers:chars isARepeat:NO keyCode:code] atStart:NO];
}
void checkDocuments(NSWindow* host,void (^finish)(bool)) {
    NSMenu* file=[NSApp.mainMenu itemWithTitle:@"File"].submenu;
    NSMenu* assets=[file itemAtIndex:0].submenu;
    NSMenu* tools=[NSApp.mainMenu itemWithTitle:@"Tools"].submenu;
    NSButton* texture=nil;
    for (NSWindow* w in NSApp.windows) {
        if (w!=host && w.visible) texture=(NSButton*)find(w.contentView,NSButton.class,@"Texture");
        if (texture) break;
    }
    if (!texture) { NSLog(@"Missing floating Texture button"); finish(false); return; }
    auto* browser=texture.window;
    auto* size=(NSButton*)find(browser.contentView,NSButton.class,@"\u2713 Large Tiles");
    if (!size) { NSLog(@"Missing checked Large Tiles button"); finish(false); return; }
    [size performClick:nil]; // Workshop uses small tiles. Reference starts large.
    [file update];
    [file performActionForItemAtIndex:3];
    [assets update]; [tools update]; [file update];
    if (texture.enabled || [assets itemAtIndex:1].enabled || [file itemAtIndex:3].state!=NSControlStateValueOn ||
        [tools itemAtIndex:0].state!=NSControlStateValueOn || ![size.title isEqual:@"\u2713 Large Tiles"]) {
        NSLog(@"Reference state mismatch title=%@ toolbar=%d menu=%d selected=%ld large=%ld caption=%@",
              host.title,texture.enabled,[assets itemAtIndex:1].enabled,(long)[file itemAtIndex:3].state,
              (long)[tools itemAtIndex:0].state,size.title);
        finish(false); return;
    }
    __block int stage=0;
    [NSTimer scheduledTimerWithTimeInterval:.14 repeats:YES block:^(NSTimer* t) {
        [assets update]; [tools update];
        bool ok=false;
        switch (++stage) {
        case 1:
            ok=[host.title containsString:@"Reference"];
            postKey(browser,'l',37,NSEventModifierFlagCommand);
            break;
        case 2:
            ok=[host.title containsString:@"Small tiles"] && [size.title isEqual:@"Large Tiles"] &&
                [tools itemAtIndex:0].state==NSControlStateValueOff;
            postKey(browser,'0',29,NSEventModifierFlagCommand);
            break;
        case 3:
            ok=[host.title containsString:@"No document"] && !size.enabled && ![tools itemAtIndex:0].enabled;
            postKey(browser,'l',37,NSEventModifierFlagCommand);
            postKey(browser,'1',18,NSEventModifierFlagCommand);
            break;
        case 4:
            ok=[host.title containsString:@"Workshop"] && texture.enabled && [assets itemAtIndex:1].enabled &&
                size.enabled && [size.title isEqual:@"Large Tiles"];
            postKey(browser,'t',17,NSEventModifierFlagCommand);
            break;
        case 5:
            ok=[host.title containsString:@"Texture 306"];
            break;
        }
        if (!ok || stage==5) {
            if (!ok) NSLog(@"Document command stage %d failed with title %@",stage,host.title);
            [t invalidate]; finish(ok);
        }
    }];
    postKey(browser,'t',17,NSEventModifierFlagCommand);
}
void checkPalette(NSWindow* host,void (^finish)(bool)) {
    NSTextView* field=nil;
    for (NSWindow* w in NSApp.windows) {
        if (w!=host && w.visible) field=(NSTextView*)find(w.contentView,NSClassFromString(@"XNFormText"));
        if (field) break;
    }
    if (!field || field.window==host || field.window.firstResponder!=field) { finish(false); return; }
    NSMenu* file=[NSApp.mainMenu itemWithTitle:@"File"].submenu;
    NSMenu* tools=[NSApp.mainMenu itemWithTitle:@"Tools"].submenu;
    NSMenu* view=[NSApp.mainMenu itemWithTitle:@"View"].submenu;
    if (!file || !tools || !view) { NSLog(@"Missing workspace menus before palette"); finish(false); return; }
    [field insertText:@"Oak" replacementRange:NSMakeRange(0,field.string.length)];
    field.selectedRange=NSMakeRange(1,0);
    __block int stage=0, ticks=0;
    auto* timer=[NSTimer timerWithTimeInterval:.08 repeats:YES block:^(NSTimer* t) {
        NSWindow* dialog=NSApp.modalWindow;
        if (++ticks>50) {
            NSLog(@"Palette timeout stage=%d title=%@ modal=%@ visible=%d first=%@ owner=%@ caret=%@",
                  stage,host.title,dialog.title,dialog.visible,dialog.firstResponder,field.window.firstResponder,
                  NSStringFromRange(field.selectedRange));
            NSLog(@"Key window=%@ menus=%@",NSApp.keyWindow.title,[NSApp.mainMenu.itemArray valueForKey:@"title"]);
            [t invalidate];
            if (dialog) { [NSApp abortModal]; [dialog close]; }
            [NSTimer scheduledTimerWithTimeInterval:.1 repeats:NO block:^(NSTimer*) { finish(false); }];
            return;
        }
        if (stage%2==0) {
            if (![dialog.title isEqual:@"Command Palette"] || ![dialog.firstResponder isKindOfClass:NSTextView.class]) return;
            auto* search=(NSTextView*)dialog.firstResponder;
            NSString* query=stage==0 ? @"zzzz" : stage==2 ? @"тЕкСтУр" : @"New Asset";
            [search insertText:query replacementRange:NSMakeRange(0,0)];
            NSLog(@"Palette stage=%d query=%@ key=%@",stage,search.string,NSApp.keyWindow.title);
            if (stage==4) {
                postKey(dialog,NSDownArrowFunctionKey,125);
                postKey(dialog,NSUpArrowFunctionKey,126);
                postKey(dialog,NSDownArrowFunctionKey,125);
            }
            if (stage==0) postKey(dialog,27,53);
            else postKey(dialog,13,36);
            ++stage;
        } else if (!dialog) {
            // Modal teardown and the selected command finish after the dialog disappears.
            // A background app may have no key window. The floating window
            // must still restore its text responder and the original menus.
            if ((NSApp.keyWindow && NSApp.keyWindow!=field.window) || field.window.firstResponder!=field ||
                [NSApp.mainMenu itemWithTitle:@"File"].submenu!=file ||
                [NSApp.mainMenu itemWithTitle:@"Tools"].submenu!=tools ||
                [NSApp.mainMenu itemWithTitle:@"View"].submenu!=view) return;
            if (stage==1) {
                if (![host.title containsString:@"t 303"] || !NSEqualRanges(field.selectedRange,NSMakeRange(1,0))) return;
                [field insertText:@"X" replacementRange:NSMakeRange(NSNotFound,0)];
                if (![field.string isEqual:@"OXak"]) return;
                [field insertText:@"" replacementRange:NSMakeRange(0,field.string.length)];
            } else if (stage==3 && ![host.title containsString:@"Texture 304"]) return;
            if (stage==5) {
                if (![host.title containsString:@"Texture 305"]) return;
                [t invalidate]; finish(true); return;
            }
            ++stage;
            postKey(field.window,'p',35,NSEventModifierFlagCommand);
        }
    }];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSDefaultRunLoopMode];
    postKey(field.window,'p',35,NSEventModifierFlagCommand);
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
                    NSLog(@"After Command+T: %@",w.title);
                    if (![w.title containsString:@"t 303"]) { [w performClose:nil]; return; }
                    checkPalette(w,^(bool ok) {
                        if (!ok) { [w performClose:nil]; return; }
                        checkDocuments(w,^(bool docs) { passed=docs; [w performClose:nil]; });
                    });
                }];
                break;
            }
        }];
        int rc=runExample(); [timer invalidate];
        return rc || !passed;
    }
}
