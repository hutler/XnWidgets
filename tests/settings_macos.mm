#import <AppKit/AppKit.h>
#include "preferences.hpp"
#include <cstdlib>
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
void replace(NSTextView* editor,NSString* s) {
    [editor.window makeFirstResponder:editor];
    [editor insertText:s replacementRange:NSMakeRange(0,editor.string.length)];
}
}
int main() {
    @autoreleasepool {
        NSString* temp=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
        setenv("HOME",temp.fileSystemRepresentation,1);
        [NSApplication sharedApplication];
        __block bool passed=false;
        auto* timer=[NSTimer scheduledTimerWithTimeInterval:.05 repeats:YES block:^(NSTimer* t) {
            for (NSWindow* w in NSApp.windows) if ([w.title isEqual:@"Настройки — XnWidgets"] && w.visible) {
                [t invalidate];
                [w setContentSize:NSMakeSize(370,200)];
                auto* root=w.contentView;
                auto button=[&](NSString* s){return (NSButton*)find(root,NSButton.class,s);};
                auto field=[&](NSString* s){return (NSTextView*)find(root,NSTextView.class,s);};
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
                replace(scale,@"115");
                [appearance performClick:nil];
                bool hidden=title.hiddenOrHasHiddenAncestor && !find(root,NSBox.class,@"Окно");
                for (NSString* s in @[@"Системная",@"Светлая",@"Тёмная"]) [button(s) performClick:nil];
                auto* accent=field(@"#E7A5ED");
                [accent.enclosingScrollView.superview scrollRectToVisible:accent.enclosingScrollView.superview.bounds];
                replace(accent,@"#123ABC");
                [general performClick:nil];
                bool retained=field(@"Compact")==title && field(@"115")==scale && toggle.state==NSControlStateValueOn;
                [appearance performClick:nil];
                bool appearanceKept=field(@"#123ABC")==accent && button(@"Своя");
                [button(@"Применить") performClick:nil];
                auto s=demo::loadSettings();
                passed=title && scale && accent && compact && bottom && hidden && retained && appearanceKept &&
                    [w.title isEqual:@"Compact"] && s.title==L"Compact" && s.scale==115 && s.topmost &&
                    s.choice==demo::ThemeChoice::custom && s.accent==0x123abc;
                if (!passed) NSLog(@"compact=%d bottom=%d hidden=%d retained=%d appearance=%d title=%@ scale=%@ accent=%@ stored=%g",
                                      compact,bottom,hidden,retained,appearanceKept,w.title,scale.string,accent.string,s.scale);
                [w performClose:nil]; break;
            }
        }];
        int rc=runExample();
        [timer invalidate];
        [NSFileManager.defaultManager removeItemAtPath:temp error:nil];
        return rc || !passed;
    }
}
