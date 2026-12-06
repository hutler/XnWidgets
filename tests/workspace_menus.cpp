#include "xn/dock.hpp"
#include "xn/extensions/nodes.hpp"
#include "xn/extensions/sequencer.hpp"
#include <iostream>
#include <stdexcept>
#ifdef __APPLE__
#import <AppKit/AppKit.h>
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#endif

namespace {
using namespace xn::dock;
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

#ifdef __APPLE__
NSWindow* host(NativeHandle h) { return ((__bridge NSView*)h.view).window; }
bool shown(NativeHandle h) { return host(h).visible; }
NSView* surface(NativeHandle probe) {
    for (NSView* view in host(probe).contentView.subviews)
        if (!view.hidden && [view isKindOfClass:NSClassFromString(@"XNWorkspaceSurface")]) return view;
    throw std::runtime_error("graph view");
}
NSEvent* mouse(NSView* v, NSEventType type, int x, int y, int clicks) {
    return [NSEvent mouseEventWithType:type location:[v convertPoint:NSMakePoint(x,y) toView:nil]
        modifierFlags:0 timestamp:0 windowNumber:v.window.windowNumber context:nil eventNumber:1 clickCount:clicks pressure:1];
}
struct Driver {
    NSMenu* menu = nil;
    NSView* contextView = nil;
    void context(NativeHandle probe) {
        contextView=surface(probe);
    }
    void view(NativeHandle probe) {
        [host(probe) makeKeyAndOrderFront:nil];
        menu=[NSApp.mainMenu itemWithTitle:@"View"].submenu;
        if (!menu) NSLog(@"key=%@ main=%@ bar=%@ items=%@",NSApp.keyWindow,NSApp.mainWindow,NSApp.mainMenu,NSApp.mainMenu.itemArray);
        require(menu!=nil,"View in active workspace menu bar");
        [menu update];
    }
    void choose(NativeHandle, int index, bool checked=false) {
        if (contextView) {
            [contextView.window makeKeyAndOrderFront:nil];
            __block bool tracked=false;
            auto* center=NSNotificationCenter.defaultCenter;
            id observer=[center addObserverForName:NSMenuDidBeginTrackingNotification object:nil queue:nil
                usingBlock:^(NSNotification* note) {
                    NSMenu* popup=note.object;
                    NSTimer* timer=[NSTimer timerWithTimeInterval:0.02 repeats:NO block:^(NSTimer*) {
                        tracked=popup.numberOfItems==3 && ![popup itemAtIndex:0].enabled;
                        if (tracked && index>=0) [popup performActionForItemAtIndex:index];
                        [popup cancelTrackingWithoutAnimation];
                    }];
                    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSEventTrackingRunLoopMode];
                    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
                }];
            [contextView rightMouseDown:mouse(contextView,NSEventTypeRightMouseDown,200,160,1)];
            [center removeObserver:observer];
            contextView=nil;
            require(tracked,"right click opened the native context menu with a disabled item");
            return;
        }
        if (index >= 0) {
            auto* item=[menu itemAtIndex:index];
            require(item.enabled && (item.state==NSControlStateValueOn)==checked,"enabled item and checkmark");
            [menu performActionForItemAtIndex:index];
        } else [menu cancelTracking];
        menu=nil;
    }
    void enterGroup(NativeHandle probe) {
        NSView* v=surface(probe);
        [v mouseDown:mouse(v,NSEventTypeLeftMouseDown,48,52,2)];
        [v mouseUp:mouse(v,NSEventTypeLeftMouseUp,48,52,2)];
    }
    void back(NativeHandle probe) {
        NSView* v=surface(probe);
        [v keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0
            windowNumber:v.window.windowNumber context:nil characters:@"\x7f" charactersIgnoringModifiers:@"\x7f"
            isARepeat:NO keyCode:51]];
    }
};
#else
std::vector<::Window> children(Display* d, ::Window window, ::Window& parent) {
    ::Window root{}, *list=nullptr;
    unsigned count=0;
    XQueryTree(d,window,&root,&parent,&list,&count);
    std::vector<::Window> result;
    if (list) { result.assign(list,list+count); XFree(list); }
    return result;
}
::Window host(NativeHandle h) {
    ::Window parent{};
    children(static_cast<Display*>(h.display),h.xid,parent);
    return parent;
}
bool shown(NativeHandle h) {
    XWindowAttributes a{};
    return XGetWindowAttributes(static_cast<Display*>(h.display),host(h),&a) && a.map_state==IsViewable;
}
struct Driver {
    ::Window menuOwner=0;
    ::Window surface(NativeHandle h) {
        auto* d=static_cast<Display*>(h.display);
        ::Window ignored{};
        for (auto w:children(d,host(h),ignored)) {
            XWindowAttributes a{};
            if (w!=h.xid && XGetWindowAttributes(d,w,&a) && a.map_state==IsViewable) return w;
        }
        throw std::runtime_error("graph child window");
    }
    void click(Display* d, ::Window w, int button, int x, int y, Time time=CurrentTime) {
        for (int type : {ButtonPress,ButtonRelease}) {
            XEvent e{};
            auto& b=e.xbutton;
            b.type=type; b.display=d; b.window=w; b.root=DefaultRootWindow(d); b.button=button;
            b.x=x; b.y=y; b.time=time; b.same_screen=True;
            ::Window ignored{};
            XTranslateCoordinates(d,w,b.root,x,y,&b.x_root,&b.y_root,&ignored);
            XSendEvent(d,w,False,type==ButtonPress ? ButtonPressMask : ButtonReleaseMask,&e);
        }
        XFlush(d);
    }
    void key(Display* d, ::Window w, KeySym sym) {
        XEvent e{};
        e.xkey.type=KeyPress; e.xkey.display=d; e.xkey.window=w; e.xkey.root=DefaultRootWindow(d);
        e.xkey.same_screen=True; e.xkey.keycode=XKeysymToKeycode(d,sym);
        XSendEvent(d,w,False,KeyPressMask,&e); XFlush(d);
    }
    void context(NativeHandle h) {
        menuOwner=surface(h); click(static_cast<Display*>(h.display),menuOwner,Button3,200,160);
    }
    void view(NativeHandle h) {
        menuOwner=host(h); click(static_cast<Display*>(h.display),menuOwner,Button1,10,10);
    }
    void choose(NativeHandle h,int index,bool=false) {
        auto* d=static_cast<Display*>(h.display);
        ::Window ignored{};
        for (auto w : children(d,DefaultRootWindow(d),ignored)) {
            ::Window owner{};
            if (!XGetTransientForHint(d,w,&owner) || owner!=menuOwner) continue;
            if (index<0) key(d,w,XK_Escape);
            else {
                XWindowAttributes a{};
                XGetWindowAttributes(d,w,&a);
                const int rows = menuOwner==host(h) ? 4 : 3;
                click(d,w,Button1,20,(2*index+1)*a.height/(2*rows));
            }
            return;
        }
        throw std::runtime_error("mapped X11 popup");
    }
    void enterGroup(NativeHandle h) {
        auto* d=static_cast<Display*>(h.display);
        auto w=surface(h); click(d,w,Button1,48,52,100); click(d,w,Button1,48,52,180);
    }
    void back(NativeHandle h) { key(static_cast<Display*>(h.display),surface(h),XK_BackSpace); }
};
#endif

int check() {
    using namespace xn;
    nodes::Graph graph;
    graph.registerType({L"Group",{},true}); graph.registerType({L"Value",{}});
    const auto group=graph.add(L"Group",{20,20});
    nodes::Editor editor(graph);
    editor.contextMenu=[](nodes::Point) { return std::vector<SurfaceAction>{{L"Unavailable",{}}}; };
    int edits=0;
    editor.onEdit=[&]{++edits;};
    sequencer::Sequence sequence(0,100);
    sequencer::Editor timeline(sequence);
    Workspace w(L"Workspace menu test");
    NativeHandle main{}, floating{};
    NativePanel first,second;
    first.onCreate=[&](auto v){main=v.handle;};
    second.onCreate=[&](auto v){floating=v.handle;};
    if (!w.addPanel({1,L"Graph",editor.surface()}) || !w.addPanel({2,L"Sequencer",timeline.surface()}) ||
        !w.addPanel({3,L"Main probe",first}) || !w.addPanel({4,L"Floating probe",second}) ||
        !w.setViewMenu(L"View",{1,2},L"Reset") || w.setViewMenu(L"Invalid",{2,2},L"Reset") ||
        w.setViewMenu(L"Invalid",{42},L"Reset")) return 1;
    Driver driver;
    int step=0;
    bool ok=false;
    WorkspaceEvents events;
    events.frameIntervalMs=40;
    events.onOpened=[&] { w.setPanelVisible(4,false); };
    events.onTick=[&] {
        try {
            switch (++step) {
            case 2: driver.context(main); break;
            case 3: driver.choose(main,-1); break;
            case 4: require(!edits && graph.nodes().size()==1,"cancel leaves graph intact"); driver.context(main); break;
            case 5: driver.choose(main,2); break;
            case 6: {
                require(edits==1 && graph.nodes().size()==2,"one new node");
                const auto& node=graph.nodes().rbegin()->second;
                require(node.type==L"Value" && node.position.x==184 && node.position.y==144,"node type and click position");
                driver.enterGroup(main); break;
            }
            case 7: require(&editor.currentGraph()==graph.subgraph(group),"enter subgraph"); driver.back(main); break;
            case 8: require(&editor.currentGraph()==&graph,"return to parent"); driver.view(floating); break;
            case 9: driver.choose(floating,1,true); break;
            case 10: require(!w.isPanelVisible(2) && !shown(floating),"hide sequencer"); driver.view(main); break;
            case 11: driver.choose(main,1); break;
            case 12:
                require(w.isPanelVisible(2) && shown(floating) && host(main)!=host(floating),"return sequencer");
                require(w.dockPanel(2,1,Placement::right),"dock sequencer"); driver.view(main); break;
            case 13: driver.choose(main,3); break;
            case 14: require(w.isPanelVisible(1) && w.isPanelVisible(2) && shown(floating) && edits==1,"reset workspace");
#ifdef __APPLE__
                require(surface(floating)!=nil,"sequencer back in initial window");
#else
                require(driver.surface(floating)!=0,"sequencer back in initial window");
#endif
                ok=true; w.requestClose(); break;
            }
        } catch (const std::exception& e) {std::cerr<<"menu step "<<step<<": "<<e.what()<<'\n'; w.requestClose();}
    };
    return w.run({{1,3},{2,4}},events)==0 && ok ? 0 : 1;
}
}
int main() {
#ifdef __APPLE__
    @autoreleasepool {return check();}
#else
    return check();
#endif
}
