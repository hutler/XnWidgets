#import <AppKit/AppKit.h>
#include "preferences.hpp"
#include <cstdlib>
#include <cmath>
int runExample();
namespace {
NSView* find(NSView* v,Class type,NSString* value=nil) {
    if (v.hiddenOrHasHiddenAncestor) return nil;
    if ([v isKindOfClass:type]) {
        if (!value) return v;
        if ([v isKindOfClass:NSButton.class] && [((NSButton*)v).title isEqual:value]) return v;
        if ([v isKindOfClass:NSTextView.class] && [((NSTextView*)v).string isEqual:value]) return v;
        if ([v isKindOfClass:NSBox.class] && [((NSBox*)v).title isEqual:value]) return v;
    }
    for (NSView* c in v.subviews) if (auto* found=find(c,type,value)) return found;
    return nil;
}
bool trackTheme(NSPopUpButton* combo, NSString* target) {
    if (!combo) return false;
    [combo scrollRectToVisible:combo.bounds];
    [combo.window makeFirstResponder:combo];
    __block bool sent=false, expired=false;
    __block int attempts=0;
    __block NSMenu* menu=nil;
    id observer=[NSNotificationCenter.defaultCenter addObserverForName:NSMenuDidBeginTrackingNotification
        object:nil queue:nil usingBlock:^(NSNotification* note) { if (!menu) menu=note.object; }];
    auto* timer=[NSTimer timerWithTimeInterval:.15 repeats:YES block:^(NSTimer* t) {
        ++attempts;
        NSMenu* active=menu ?: combo.menu;
        if (attempts>14) {
            expired=true; [t invalidate]; [active cancelTrackingWithoutAnimation]; return;
        }
        if (sent) return;
        NSString* highlighted=active.highlightedItem.title;
        const bool commit=target && [highlighted isEqual:target];
        const unichar ch=!target ? 27 : commit ? 13 : NSDownArrowFunctionKey;
        NSLog(@"Menu key %u target=%@ highlighted=%@",unsigned(ch),target,highlighted);
        NSString* chars=[NSString stringWithCharacters:&ch length:1];
        [NSApp postEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:combo.window.windowNumber context:nil
            characters:chars charactersIgnoringModifiers:chars isARepeat:NO keyCode:!target ? 53 : commit ? 36 : 125] atStart:NO];
        if (!target || commit) sent=true;
    }];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSEventTrackingRunLoopMode];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
    [combo performClick:nil];
    [timer invalidate];
    [NSNotificationCenter.defaultCenter removeObserver:observer];
    NSLog(@"Menu ended after %d ticks, choice=%@, timeout=%d",attempts,combo.titleOfSelectedItem,expired);
    return sent && !expired;
}
bool background(NSView* root, unsigned rgb) {
    NSColor* fill=[[root valueForKey:@"fill"] colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
    return fill && std::lround(fill.redComponent*255)==(rgb>>16) &&
        std::lround(fill.greenComponent*255)==((rgb>>8)&255) && std::lround(fill.blueComponent*255)==(rgb&255);
}
void replace(NSTextView* editor,NSString* s) {
    [editor.window makeFirstResponder:editor];
    [editor insertText:s replacementRange:NSMakeRange(0,editor.string.length)];
}
}
void key(NSView* v,unsigned short code,unichar character) {
    NSString* text=[NSString stringWithCharacters:&character length:1];
    [v keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:v.window.windowNumber context:nil
        characters:text charactersIgnoringModifiers:text isARepeat:NO keyCode:code]];
}
int main(int argc,char**) {
    @autoreleasepool {
        NSString* temp=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
        const bool reopened=argc>1;
        if (!reopened) setenv("HOME",temp.fileSystemRepresentation,1);
        [NSApplication sharedApplication];
        __block bool passed=false;
        auto* timer=[NSTimer scheduledTimerWithTimeInterval:.05 repeats:YES block:^(NSTimer* t) {
            for (NSWindow* w in NSApp.windows) if ([w.contentView isKindOfClass:NSClassFromString(@"XNContentView")] && w.visible) {
                [t invalidate];
                [w setContentSize:NSMakeSize(370,200)];
                auto* root=w.contentView;
                auto button=[&](NSString* s){return (NSButton*)find(root,NSButton.class,s);};
                auto field=[&](NSString* s){return (NSTextView*)find(root,NSTextView.class,s);};
                auto* slider=(NSSlider*)find(root,NSSlider.class);
                if (reopened) {
                    passed=[w.title isEqual:@"Compact"] && field(@"112.5") && slider && slider.integerValue==113;
                    key(slider,123,NSLeftArrowFunctionKey);
                    passed=passed && field(@"112") && slider.integerValue==112;
                    [button(@"Оформление") performClick:nil];
                    auto* combo=(NSPopUpButton*)find(root,NSPopUpButton.class);
                    passed=passed && [combo.titleOfSelectedItem isEqual:@"Своя"] && background(root,0x231e2b);
                    [w performClose:nil]; break;
                }
                auto* general=button(@"Общие"), *appearance=button(@"Оформление");
                auto* title=field(@"Настройки — XnWidgets"), *scale=field(@"100");
                auto* group=find(root,NSBox.class,@"Интерфейс");
                auto* port=group.enclosingScrollView;
                bool compact=port.hasVerticalScroller && NSHeight(port.documentVisibleRect)<NSHeight(port.documentView.bounds);
                replace(title,@"Compact");
                auto* toggle=button(@"Поверх других окон");
                [toggle performClick:nil];
                [port.documentView scrollPoint:NSMakePoint(0,NSHeight(port.documentView.bounds))];
                auto* box=scale.enclosingScrollView.superview;
                bool bottom=NSContainsRect(port.documentVisibleRect,[box convertRect:box.bounds toView:port.documentView]);
                key(slider,119,NSEndFunctionKey);
                bool synced=slider && field(@"150")==scale && !button(@"+").enabled;
                replace(scale,@"112,5");
                synced=synced && slider.integerValue==113;
                key(slider,124,NSRightArrowFunctionKey);
                synced=synced && field(@"114")==scale;
                replace(scale,@"151");
                [button(@"Применить") performClick:nil];
                synced=synced && slider.integerValue==114 && demo::loadSettings().scale==100;
                replace(scale,@"114");
                [button(@"+") performClick:nil];
                synced=synced && field(@"115")==scale && slider.integerValue==115;
                [button(@"−") performClick:nil];
                synced=synced && slider.integerValue==114 && w.firstResponder==scale && NSMaxRange(scale.selectedRange)==3;
                [scale insertText:@".5" replacementRange:scale.selectedRange];
                synced=synced && field(@"114.5")==scale && slider.integerValue==115;
                replace(scale,@"112,5");
                synced=synced && demo::loadSettings().scale==100;
                [appearance performClick:nil];
                bool hidden=title.hiddenOrHasHiddenAncestor && !find(root,NSBox.class,@"Окно");
                auto* combo=(NSPopUpButton*)find(root,NSPopUpButton.class);
                bool themes=[combo.itemTitles isEqual:(@[@"Системная",@"Светлая",@"Тёмная",@"Своя"])] &&
                    [combo.titleOfSelectedItem isEqual:@"Системная"];
                auto select=[&](NSInteger index) {
                    [combo selectItemAtIndex:index];
                    [combo sendAction:combo.action to:combo.target];
                };
                const bool canceled=trackTheme(combo,nil) && combo.indexOfSelectedItem==0;
                const bool picked=trackTheme(combo,@"Светлая") && combo.indexOfSelectedItem==1;
                if (!canceled || !picked) NSLog(@"Menu canceled=%d picked=%d selected=%@",canceled,picked,combo.titleOfSelectedItem);
                themes=themes && canceled && picked && background(root,0xf3f5f6);
                select(2);
                themes=themes && background(root,0x1a1e23);
                select(3);
                themes=themes && background(root,0x231e2b) && demo::loadSettings().choice==demo::ThemeChoice::system;
                auto* accent=field(@"#E7A5ED");
                [accent.enclosingScrollView.superview scrollRectToVisible:accent.enclosingScrollView.superview.bounds];
                replace(accent,@"#123ABC");
                [general performClick:nil];
                bool retained=field(@"Compact")==title && field(@"112,5")==scale && toggle.state==NSControlStateValueOn;
                [appearance performClick:nil];
                bool appearanceKept=themes && field(@"#123ABC")==accent && [combo.titleOfSelectedItem isEqual:@"Своя"];
                [button(@"Применить") performClick:nil];
                auto s=demo::loadSettings();
                passed=synced && title && scale && accent && compact && bottom && hidden && retained && appearanceKept &&
                    [w.title isEqual:@"Compact"] && s.title==L"Compact" && s.scale==112.5 && s.topmost &&
                    s.choice==demo::ThemeChoice::custom && s.accent==0x123abc;
                if (!passed) NSLog(@"compact=%d bottom=%d hidden=%d retained=%d appearance=%d title=%@ scale=%@ accent=%@ stored=%g",
                                      compact,bottom,hidden,retained,appearanceKept,w.title,scale.string,accent.string,s.scale);
                [w performClose:nil]; break;
            }
        }];
        int rc=runExample();
        [timer invalidate];
        if (reopened) return rc || !passed;
        if (passed && !rc) {
            NSTask* child=[NSTask new];
            child.executableURL=NSBundle.mainBundle.executableURL;
            child.arguments=@[@"--reopen"];
            NSError* error=nil;
            passed=[child launchAndReturnError:&error];
            if (passed) { [child waitUntilExit]; passed=child.terminationStatus==0; }
            else NSLog(@"Relaunch failed: %@",error);
        }
        [NSFileManager.defaultManager removeItemAtPath:temp error:nil];
        return rc || !passed;
    }
}
