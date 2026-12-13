#import <AppKit/AppKit.h>
#include "skin_pixels_macos.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

int runExample(); // The same Notes entry point as the packaged executable.

namespace {
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
NSTextField* label(NSView* view,NSString* caption) {
    if ([view isKindOfClass:NSTextField.class] && [((NSTextField*)view).stringValue isEqual:caption])
        return (NSTextField*)view;
    for (NSView* child in view.subviews) if (auto* found=label(child,caption)) return found;
    return nil;
}
NSTextView* editor(NSView* view) {
    if ([view isKindOfClass:NSTextView.class]) return (NSTextView*)view;
    for (NSView* child in view.subviews) if (auto* found=editor(child)) return found;
    return nil;
}
NSWindow* panelWindow(NSString* caption) {
    for (NSWindow* w in NSApp.windows) if ([w.title isEqual:@"Заметки"] && label(w.contentView,caption)) return w;
    return nil;
}
NSButton* languageButton(NSView* view,NSString* title) {
    if ([view isKindOfClass:NSButton.class] && [((NSButton*)view).title isEqual:title]) return (NSButton*)view;
    for (NSView* child in view.subviews) if (auto* found=languageButton(child,title)) return found;
    return nil;
}
void choose(NSWindow* w,NSString* caption,bool checked=false,NSString* menuTitle=@"Вид") {
    [w makeKeyAndOrderFront:nil];
    auto* menu=[NSApp.mainMenu itemWithTitle:menuTitle].submenu;
    [menu update];
    auto* item=[menu itemWithTitle:caption];
    require(item && item.enabled && (item.state==NSControlStateValueOn)==checked,"View menu state");
    [menu performActionForItemAtIndex:[menu indexOfItem:item]];
}
using Hover = std::function<void(NSView*,const std::function<void(NSPoint)>&,NSPoint&)>;
void drag(NSWindow* w,NSPoint start,NSPoint destination,Hover hover={}) {
    NSView* root=w.contentView;
    auto down=[root convertPoint:start toView:nil];
    auto* target=[root hitTest:[root.superview convertPoint:down fromView:nil]];
    require(target==root,"hit Notes dock chrome");
    auto mouse=[&](NSEventType type,NSPoint at) {
        return [NSEvent mouseEventWithType:type location:at modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
            windowNumber:w.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
    };
    [target mouseDown:mouse(NSEventTypeLeftMouseDown,down)];
    auto move=[&](NSPoint screen) {
        [target mouseDragged:mouse(NSEventTypeLeftMouseDragged,[w convertPointFromScreen:screen])];
    };
    move(destination);
    if (hover) hover(target,move,destination);
    [target mouseUp:mouse(NSEventTypeLeftMouseUp,[w convertPointFromScreen:destination])];
}
void dragTab(NSTextView* field,NSPoint destination) {
    auto* root=field.window.contentView;
    const auto x=NSMinX([field convertRect:field.bounds toView:root])+15;
    drag(field.window,NSMakePoint(x,12),destination);
}
void closeTab(NSWindow* window,CGFloat tabX,bool releaseOutside=false) {
    const auto width=std::min<CGFloat>(140,NSWidth(window.contentView.bounds)-tabX);
    const auto start=NSMakePoint(tabX+width-14,14);
    auto end=releaseOutside ? NSMakePoint(tabX+20,14) : start;
    drag(window,start,[window convertPointToScreen:[window.contentView convertPoint:end toView:nil]]);
}
NSRect pane(NSTextView* field) {
    NSView* v=field;
    while (v && v.superview!=field.window.contentView) v=v.superview;
    require(v && !v.hidden,"visible mounted form");
    return v.frame;
}
NSView* piece(NSWindow* w,NSString* name) {
    for (NSView* view in w.contentView.subviews) if ([view.identifier isEqual:name]) return view;
    return nil;
}
void checkGuides(NSWindow* main,NSTextView* title) {
    auto* source=title.window;
    auto* root=main.contentView;
    auto screen=[&](NSPoint p) { return [main convertPointToScreen:[root convertPoint:p toView:nil]]; };
    auto initial=screen(NSMakePoint(NSMidX(root.bounds),NSMidY(root.bounds)+14));
    // setFrame and app activation reach WindowServer asynchronously. A physical mouse
    // drag starts after the windows appear; wait for the same precondition here.
    [main orderFront:nil];
    auto hit=[&]{ return [NSWindow windowNumberAtPoint:initial belowWindowWithWindowNumber:0]; };
    for (int i=0;i<60 && hit()!=main.windowNumber;++i)
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.01]];
    if (hit()!=main.windowNumber)
        NSLog(@"Receiver %ld %@, source %ld %@, pointer %@ hit %ld",(long)main.windowNumber,
              NSStringFromRect(main.frame),(long)source.windowNumber,NSStringFromRect(source.frame),
              NSStringFromPoint(initial),(long)hit());
    require(hit()==main.windowNumber,"receiving Notes window visible under the pointer");
    auto onRight=[&](const auto& move) {
        auto* tile=piece(main,@"XnDockRight");
        if (!tile) NSLog(@"Missing guide over %@, hit %ld, receiver %ld, source %ld, children %@",
                         NSStringFromPoint(initial),(long)hit(),(long)main.windowNumber,
                         (long)source.windowNumber,root.subviews);
        require(tile && tile.window==main,"destination owns right guide");
        const auto at=screen(NSMakePoint(NSMidX(tile.frame),NSMidY(tile.frame)));
        move(at);
        [root displayIfNeeded];
        auto backing=[tile convertRectToBacking:tile.bounds];
        require(NSWidth(backing)==36*main.backingScaleFactor,"destination backing pixels");
        require(appKitInk(tile,tile.bounds,0x096657,true,@"notes-right.png"),"selected right tile accent");
        return at;
    };
    drag(source,NSMakePoint(20,12),initial,[&](NSView* sender,const auto& move,NSPoint& end) {
        end=onRight(move);
        [sender cancelOperation:nil];
        require(!piece(main,@"XnDockRight") && !piece(main,@"XnDockFrameTop"),"cancel clears preview");
    });
    require(title.window==source && main.visible,"cancel preserves both windows");
    NSRect preview;
    drag(source,NSMakePoint(20,12),initial,[&](NSView*,const auto& move,NSPoint& end) {
        end=onRight(move);
        const auto old=piece(main,@"XnDockRight").frame;
        auto frame=main.frame;
        frame.size.width+=20;
        [main setFrame:frame display:YES];
        end=onRight(move);
        auto exposed=NSMakeRect(NSMinX(old)+1,NSMinY(old)+2,7,NSHeight(old)-4);
        require(!appKitInk(root,exposed,0x096657,false,@"notes-exposed.png"),"old guide pixels cleared after resize");
        auto* top=piece(main,@"XnDockFrameTop");
        auto* bottom=piece(main,@"XnDockFrameBottom");
        require(top && bottom && NSMaxX(top.frame)==NSWidth(root.bounds),"right outline follows resize");
        preview=NSUnionRect(top.frame,bottom.frame);
        require(NSMinX(preview)>0,"right split preview");
    });
    auto actual=pane(title);
    preview.origin.y+=28;
    preview.size.height-=28;
    require(title.window==main && NSEqualRects(preview,actual),"docked Details exactly fills preview");
    require(!piece(main,@"XnDockFrameTop") && !piece(main,@"XnDockRight"),"drop clears overlay");
}
// Use a point outside the source window but inside the right edge of the destination panel.
NSPoint rightEdge(NSWindow* w) {
    auto* root=w.contentView;
    auto at=[root convertPoint:NSMakePoint(NSMaxX(root.bounds)-4,NSMidY(root.bounds)) toView:nil];
    return [w convertPointToScreen:at];
}
void replace(NSTextView* field,NSString* value) {
    [field.window makeKeyAndOrderFront:nil];
    require([field.window makeFirstResponder:field],"focus Notes editor");
    [field selectAll:nil];
    [field insertText:value replacementRange:field.selectedRange];
}
void verifyFrame(NSWindow* w,const char* file) {
    double x,y,width,height;
    std::ifstream in(file);
    require(bool(in>>x>>y>>width>>height),"read saved native frame");
    const auto r=w.frame;
    const bool restored=std::abs(NSMinX(r)-x)<1 && std::abs(NSMinY(r)-y)<1 &&
                        std::abs(NSWidth(r)-width)<1 && std::abs(NSHeight(r)-height)<1;
    if (!restored)
        NSLog(@"Notes expected %@, restored %@ on %@ (work area %@, %.1fx)",
              NSStringFromRect(NSMakeRect(x,y,width,height)),NSStringFromRect(r),
              w.screen.localizedName,NSStringFromRect(w.screen.visibleFrame),w.backingScaleFactor);
    require(restored,"restored native frame");
}

int exercise(const std::string& phase,const char* frameFile) {
    [NSApplication sharedApplication];
    __block bool passed=false;
    NSTimer* timer=[NSTimer scheduledTimerWithTimeInterval:.15 repeats:YES block:^(NSTimer* t) {
        auto* main=panelWindow(@"Текст заметки");
        if (!main.visible) return;
        [t invalidate];
        try {
            [NSApp activateIgnoringOtherApps:YES];
            auto* info=panelWindow(@"Заголовок");
            if (phase=="hidden") {
                require(!info.visible,"hidden panel stays hidden on restart");
                choose(main,@"Сведения");
                info=panelWindow(@"Заголовок");
            }
            require(info.visible && (info==main)==(phase=="split"),"restored panel hosts");
            auto* title=editor(label(info.contentView,@"Заголовок").superview);
            auto* body=editor(label(main.contentView,@"Текст заметки").superview);
            require(title && body,"both editors mounted");
            const auto area=main.screen.visibleFrame;
            const auto width=std::floor(NSWidth(area)*.4);
            const auto left=NSMakeRect(NSMinX(area)+10,NSMinY(area)+30,width,320);
            NSScreen* second=main.screen;
            for (NSScreen* candidate in NSScreen.screens) if (candidate!=main.screen) {second=candidate; break;}
            const auto other=second.visibleFrame;
            const auto right=NSMakeRect(NSMaxX(other)-width-10,NSMinY(other)+70,width,310);
            if (phase=="create") {
                require(info.visible,"initial details visible");
                [main setFrame:left display:YES]; [info setFrame:right display:YES];
                replace(body,@"Первая\nстрока 猫 четыре");
                require(label(info.contentView,@"Слов в заметке: 4"),"live Unicode word count");
                if (std::getenv("XN_NOTES_TWO_SCREENS"))
                    require(main.screen!=info.screen && main.backingScaleFactor!=info.backingScaleFactor,
                            "two distinct displays with different backing scales");
                NSLog(@"Notes Details %@ at %.1fx -> %@ at %.1fx",info.screen.localizedName,
                      info.backingScaleFactor,main.screen.localizedName,main.backingScaleFactor);
                checkGuides(main,title);
                require(title.window==main && body.window==main,"docked beside draft");
                replace(title,@"Узел-abc");
                title.selectedRange=NSMakeRange(5,3);
                [main zoom:nil];
                require(main.zoomed,"zoom Notes before detaching");
                auto region=pane(title);
                auto own=[main.contentView convertPoint:NSMakePoint(NSMidX(region),NSMidY(region)) toView:nil];
                dragTab(title,[main convertPointToScreen:own]);
                info=title.window;
                require(info && info!=main && info.firstResponder==title &&
                        NSEqualRanges(title.selectedRange,NSMakeRange(5,3)),"floating editor selection and focus");
                auto* toggle=languageButton(main.contentView,@"English");
                require(toggle,"language button");
                [toggle performClick:nil];
                require([info.title isEqual:@"Notes"] && label(info.contentView,@"Title") &&
                        [title.string isEqual:@"Узел-abc"] && NSEqualRanges(title.selectedRange,NSMakeRange(5,3)),
                        "English captions preserve floating selection");
                [info sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
                    timestamp:0 windowNumber:info.windowNumber context:nil characters:@"z" charactersIgnoringModifiers:@"z"
                    isARepeat:NO keyCode:6]];
                require([title.string isEqual:@"Узел-z"] && [body.string isEqual:@"Первая\nстрока 猫 четыре"],
                        "typing replaces selection without refocus");
                closeTab(info,0);
                require(!info.visible,"English Details tab closes");
                choose(main,@"Details",false,@"View");
                require(title.window==info && info.visible && [title.string isEqual:@"Узел-z"] &&
                        NSEqualRanges(title.selectedRange,NSMakeRange(6,0)),"View Details retains caret");
                [toggle performClick:nil];
                require(label(main.contentView,@"Текст заметки"),"Russian restored");
                [main zoom:nil];
                [info setFrame:right display:YES];
                auto r=info.frame;
                std::ofstream out(frameFile);
                out<<NSMinX(r)<<' '<<NSMinY(r)<<' '<<NSWidth(r)<<' '<<NSHeight(r)<<'\n';
                require(out.good(),"record floating window bounds");
            } else if (phase=="visible") {
                require(info.visible,"floating details reopened");
                verifyFrame(info,frameFile);
                closeTab(info,0,true);
                require(info.visible,"release outside close button keeps details");
                closeTab(info,0);
                require(!info.visible,"hide floating details");
            } else if (phase=="hidden") {
                verifyFrame(info,frameFile);
                dragTab(title,rightEdge(main));
                require(title.window==main,"dock before saving split");
                auto a=pane(body), b=pane(title);
                auto start=NSMakePoint((NSMaxX(a)+NSMinX(b))/2,100);
                auto end=[main.contentView convertPoint:NSMakePoint(start.x+40,100) toView:nil];
                drag(main,start,[main convertPointToScreen:end]);
                require(NSWidth(pane(body))>NSWidth(a)+30,"move divider");
                std::ofstream out(frameFile);
                out<<NSWidth(pane(body))<<' '<<NSMinX(pane(title));
                require(out.good(),"record divided panel frames");
            } else {
                CGFloat bodyWidth,titleX;
                std::ifstream in(frameFile);
                require(bool(in>>bodyWidth>>titleX) && std::abs(NSWidth(pane(body))-bodyWidth)<1 &&
                        std::abs(NSMinX(pane(title))-titleX)<1,"restored split and divider");
                replace(body,@"После сброса"); replace(title,@"Мой заголовок");
                closeTab(main,NSMinX(pane(title)));
                require(main.visible && title.hiddenOrHasHiddenAncestor,"close docked details");
                choose(main,@"Сведения");
                require(std::abs(NSMinX(pane(title))-titleX)<1 && [title.string isEqual:@"Мой заголовок"],
                        "reopened split retains position and title");
                choose(main,@"Сбросить раскладку");
                require(title.window.visible && title.window!=body.window && [title.string isEqual:@"Мой заголовок"] &&
                        [body.string isEqual:@"После сброса"] && label(title.window.contentView,@"Слов в заметке: 2"),
                        "reset restored both windows and kept current edits");
                [main setFrame:left display:YES];
                [title.window setFrame:right display:YES];
                checkGuides(title.window,body);
                require(main.visible && body.window!=main && body.window==title.window,
                        "reverse drag keeps the empty primary host");
            }
            passed=true;
        } catch (const std::exception& e) { std::cerr<<phase<<": "<<e.what()<<'\n'; }
        [main performClose:nil];
    }];
    int result=runExample();
    [timer invalidate];
    return result==0 && passed ? 0 : 1;
}
}
int main(int argc,char** argv) {
    if (argc!=3) return 2;
    @autoreleasepool { return exercise(argv[1],argv[2]); }
}
