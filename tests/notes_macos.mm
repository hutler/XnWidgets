#import <AppKit/AppKit.h>
#include <cmath>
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
void choose(NSWindow* w,NSString* caption,bool checked=false) {
    [w makeKeyAndOrderFront:nil];
    auto* menu=[NSApp.mainMenu itemWithTitle:@"Вид"].submenu;
    [menu update];
    auto* item=[menu itemWithTitle:caption];
    require(item && item.enabled && (item.state==NSControlStateValueOn)==checked,"View menu state");
    [menu performActionForItemAtIndex:[menu indexOfItem:item]];
}
void drag(NSWindow* w,NSPoint start,NSPoint destination) {
    NSView* root=w.contentView;
    auto down=[root convertPoint:start toView:nil];
    auto end=[w convertPointFromScreen:destination];
    auto* target=[root hitTest:[root.superview convertPoint:down fromView:nil]];
    require(target==root,"hit Notes dock chrome");
    auto mouse=[&](NSEventType type,NSPoint at) {
        return [NSEvent mouseEventWithType:type location:at modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
            windowNumber:w.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
    };
    [target mouseDown:mouse(NSEventTypeLeftMouseDown,down)];
    [target mouseDragged:mouse(NSEventTypeLeftMouseDragged,end)];
    [target mouseUp:mouse(NSEventTypeLeftMouseUp,end)];
}
void dragTab(NSTextView* field,NSPoint destination) {
    auto* root=field.window.contentView;
    const auto x=NSMinX([field convertRect:field.bounds toView:root])+15;
    drag(field.window,NSMakePoint(x,12),destination);
}
NSRect pane(NSTextView* field) {
    NSView* v=field;
    while (v && v.superview!=field.window.contentView) v=v.superview;
    require(v && !v.hidden,"visible mounted form");
    return v.frame;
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
    require(std::abs(NSMinX(r)-x)<1 && std::abs(NSMinY(r)-y)<1 &&
            std::abs(NSWidth(r)-width)<1 && std::abs(NSHeight(r)-height)<1,"restored native frame");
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
            const auto right=NSMakeRect(NSMaxX(area)-width-10,NSMinY(area)+70,width,310);
            if (phase=="create") {
                require(info.visible,"initial details visible");
                [main setFrame:left display:YES]; [info setFrame:right display:YES];
                replace(body,@"Первая\nстрока 猫 четыре");
                require(label(info.contentView,@"Слов в заметке: 4"),"live Unicode word count");
                dragTab(title,rightEdge(main));
                require(title.window==main && body.window==main,"docked beside draft");
                replace(title,@"Узел-abc");
                title.selectedRange=NSMakeRange(5,3);
                dragTab(title,NSMakePoint(NSMinX(area)+2,NSMinY(area)+2));
                info=title.window;
                require(info && info!=main && info.firstResponder==title &&
                        NSEqualRanges(title.selectedRange,NSMakeRange(5,3)),"floating editor selection and focus");
                [info sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
                    timestamp:0 windowNumber:info.windowNumber context:nil characters:@"z" charactersIgnoringModifiers:@"z"
                    isARepeat:NO keyCode:6]];
                require([title.string isEqual:@"Узел-z"] && [body.string isEqual:@"Первая\nстрока 猫 четыре"],
                        "typing replaces selection without refocus");
                [info setFrame:right display:YES];
                auto r=info.frame;
                std::ofstream out(frameFile);
                out<<NSMinX(r)<<' '<<NSMinY(r)<<' '<<NSWidth(r)<<' '<<NSHeight(r)<<'\n';
                require(out.good(),"record floating window bounds");
            } else if (phase=="visible") {
                require(info.visible,"floating details reopened");
                verifyFrame(info,frameFile);
                choose(info,@"Сведения",true);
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
                choose(main,@"Сбросить раскладку");
                require(title.window.visible && title.window!=body.window && [title.string isEqual:@"Мой заголовок"] &&
                        [body.string isEqual:@"После сброса"] && label(title.window.contentView,@"Слов в заметке: 2"),
                        "reset restored both windows and kept current edits");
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
