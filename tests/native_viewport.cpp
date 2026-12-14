#include "xn/dock.hpp"
#include "xn/keyed_tree.hpp"
#include "xn/extensions/curves.hpp"
#include <cstdio>
#include <cmath>
#include <chrono>
#include <thread>
#ifdef _WIN32
#include "win32_demo.hpp"
#elif defined(__APPLE__)
#import <AppKit/AppKit.h>
#else
#include <X11/Xlib.h>
#include <X11/keysym.h>
#endif

namespace {
using namespace xn::dock;
std::uintptr_t parent(NativeHandle h) {
#ifdef _WIN32
    return reinterpret_cast<std::uintptr_t>(GetParent(static_cast<HWND>(h.view)));
#elif defined(__APPLE__)
    return reinterpret_cast<std::uintptr_t>((__bridge void*)((__bridge NSView*)h.view).window);
#else
    ::Window root{},p{},*kids=nullptr;
    unsigned n=0;
    XQueryTree(static_cast<Display*>(h.display),h.xid,&root,&p,&kids,&n);
    if (kids) XFree(kids);
    return p;
#endif
}
bool matchesClient(const NativeViewport& s) {
#ifdef _WIN32
    RECT r{};
    return GetClientRect(static_cast<HWND>(s.handle.view),&r) && r.right==s.width && r.bottom==s.height;
#elif defined(__APPLE__)
    auto* v=(__bridge NSView*)s.handle.view;
    auto size=[v convertRectToBacking:v.bounds].size;
    return std::lround(size.width)==s.width && std::lround(size.height)==s.height;
#else
    XWindowAttributes a{};
    return XGetWindowAttributes(static_cast<Display*>(s.handle.display),s.handle.xid,&a) &&
           a.width==s.width && a.height==s.height;
#endif
}
bool dragInSurface(const NativeViewport& view,int localX,int startY,int endY) {
#ifdef _WIN32
    auto child=static_cast<HWND>(view.handle.view), host=GetParent(child);
    RECT r{}; GetWindowRect(child,&r); MapWindowPoints(nullptr,host,reinterpret_cast<POINT*>(&r),2);
    RECT bar{};
    HWND splitter=FindWindowExW(host,nullptr,L"XnWidgets.Splitter",nullptr);
    if (!splitter || !GetWindowRect(splitter,&bar)) return false;
    MapWindowPoints(nullptr,host,reinterpret_cast<POINT*>(&bar),2);
    int x=bar.right+int(localX*view.scale), first=r.top+int(startY*view.scale), last=r.top+int(endY*view.scale);
    SendMessageW(host,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,first));
    SendMessageW(host,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x,last));
    SendMessageW(host,WM_LBUTTONUP,0,MAKELPARAM(x,last));
    return true;
#elif defined(__APPLE__)
    NSView* child=(__bridge NSView*)view.handle.view;
    for (NSView* tree in child.superview.subviews) if ([tree isKindOfClass:NSClassFromString(@"XNWorkspaceSurface")]) {
        auto event=[&](NSEventType type,int y) {
            return [NSEvent mouseEventWithType:type location:[tree convertPoint:NSMakePoint(localX,y) toView:nil]
                modifierFlags:0 timestamp:0 windowNumber:tree.window.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
        };
        [tree mouseDown:event(NSEventTypeLeftMouseDown,startY)];
        [tree mouseDragged:event(NSEventTypeLeftMouseDragged,endY)];
        [tree mouseUp:event(NSEventTypeLeftMouseUp,endY)];
        return true;
    }
    return false;
#else
    auto* d=static_cast<Display*>(view.handle.display);
    ::Window root{},p{},*kids=nullptr,tree=0;
    unsigned n=0;
    XQueryTree(d,parent(view.handle),&root,&p,&kids,&n);
    for (unsigned i=0;i<n;++i) if (kids[i]!=view.handle.xid) tree=kids[i];
    if (kids) XFree(kids);
    if (!tree) return false;
    auto mouse=[&](int type,long mask,int y) {
        XEvent e{};
        e.xbutton.type=type; e.xbutton.display=d; e.xbutton.window=tree;
        e.xbutton.root=root; e.xbutton.x=int(localX*view.scale); e.xbutton.y=int(y*view.scale);
        e.xbutton.button=Button1; e.xbutton.same_screen=True;
        XSendEvent(d,tree,False,mask,&e);
    };
    mouse(ButtonPress,ButtonPressMask,startY); mouse(MotionNotify,PointerMotionMask,endY); mouse(ButtonRelease,ButtonReleaseMask,endY);
    XFlush(d); return true;
#endif
}
bool checkSurface() {
    using K=KeyboardKind;
    std::vector<K> actual;
    Workspace w(L"Surface input");
    NativeViewport state;
    NativePanel probe;
    probe.onCreate=probe.onChange=[&](const NativeViewport& s){ state=s; };
    Surface canvas;
    bool painted=false,ok=true;
    int tick=0;
    auto icon=std::make_shared<xn::ui::Icon>();
    icon->width=icon->height=2;
    icon->pixels={0xff000000,0x80ff0000,0x00000000,0xffffffff};
    canvas.paint=[&](Canvas& c,int,int,auto&){painted=c.overlay(2,2,16,16,*icon);};
    canvas.onKeyboard=[&](const KeyboardEvent& k) {
        if (k.kind!=K::text && k.kind!=K::focusIn && k.kind!=K::focusOut) actual.push_back(k.kind);
        return true;
    };
    if (!w.addPanel({1,L"Viewport",probe}) || !w.addPanel({2,L"Surface with a long title",canvas,icon})) return false;
    WorkspaceEvents events;
    events.frameIntervalMs=25;
    events.onOpened=[&]{ok=w.dockPanel(2,1,Placement::right);};
    events.onTick=[&]{
        ++tick;
        if (tick==2) ok=ok && dragInSurface(state,20,20,21);
        if (tick==4 && ok) {
#ifdef _WIN32
            auto child=static_cast<HWND>(state.handle.view),host=GetParent(child);
            for (auto msg:{WM_KEYDOWN,WM_KEYDOWN,WM_KEYUP,WM_KEYDOWN}) SendMessageW(host,msg,'A',30<<16);
            SetFocus(child);
#elif defined(__APPLE__)
            auto* child=(__bridge NSView*)state.handle.view;
            auto* win=child.window;
            NSResponder* view=win.firstResponder;
            for (int i=0;i<4;++i) {
                auto* e=[NSEvent keyEventWithType:i==2?NSEventTypeKeyUp:NSEventTypeKeyDown location:NSZeroPoint
                    modifierFlags:0 timestamp:0 windowNumber:win.windowNumber context:nil
                    characters:@"a" charactersIgnoringModifiers:@"a" isARepeat:i==1 keyCode:0];
                if (i==2) [view keyUp:e];else [view keyDown:e];
            }
            [win makeFirstResponder:nil];
#else
            auto* d=static_cast<Display*>(state.handle.display);
            ::Window current;int revert;
            XGetInputFocus(d,&current,&revert);
            if (current==None || current==PointerRoot) {ok=false;return;}
            Time stamp=50;
            for (int t:{KeyPress,KeyPress,KeyRelease,KeyPress}) {
                XEvent e{};
                e.xkey.type=t;e.xkey.window=current;e.xkey.display=d;e.xkey.root=DefaultRootWindow(d);
                e.xkey.time=stamp++;e.xkey.keycode=XKeysymToKeycode(d,XK_a);e.xkey.same_screen=True;
                XSendEvent(d,current,False,t==KeyPress?KeyPressMask:KeyReleaseMask,&e);
            }
            XSetInputFocus(d,state.handle.xid,RevertToParent,CurrentTime);XFlush(d);
#endif
        }
        if (tick>=9) w.requestClose();
    };
    int result=w.run({{1,2}},events);
    bool passed=ok && painted && actual==std::vector<K>{K::press,K::repeat,K::release,K::press,K::cancel};
    if (!passed) std::fprintf(stderr,"surface input ok=%d painted=%d key count=%zu\n",ok,painted,actual.size());
    return !result && passed;
}

bool checkTree() {
    xn::ui::KeyedTree tree;
    const xn::ui::KeyedTree::Keys group{"brush-a","brush-b"};
    Workspace w(L"Keyed tree input");
    NativeViewport state;
    NativePanel probe;
    probe.onCreate=probe.onChange=[&](const NativeViewport& s){ state=s; };
    if (!tree.setItems({{"brush-a","",L"Brush"},{"brush-b","",L"Brush"},{"room","",L"Room"}}) ||
        !tree.select(group) || !w.addPanel({1,L"Viewport",probe}) || !w.addPanel({2,L"Tree",tree.surface()})) return false;
    int checks=0, drops=0, ticks=0;
    tree.allowDrop=[&](const auto& keys,const auto& target){++checks;return keys==group && target=="room";};
    tree.onDrop=[&](const auto&,const auto&){++drops;};
    bool ok=true;
    WorkspaceEvents events;
    events.frameIntervalMs=10;
    events.onOpened=[&]{ok=w.dockPanel(2,1,Placement::right);};
    events.onTick=[&]{
        if (++ticks==2) ok=ok && dragInSurface(state,50,10,56);
        if (drops || !ok || ticks>50) w.requestClose();
    };
    return w.run({{1,2}},events)==0 && ok && checks==1 && drops==1 && tree.selected()==group;
}
bool checkCurve() {
    xn::curves::Cubic initial;
    initial.setHandle(0,{0,1.5});
    xn::curves::Editor curve(initial);
    Workspace w(L"Curve input");
    NativeViewport state;
    NativePanel probe;
    probe.onCreate=probe.onChange=[&](const NativeViewport& s){state=s;};
    if (!w.addPanel({1,L"Viewport",probe}) || !w.addPanel({2,L"Curve",curve.surface()})) return false;
    int edits=0, ticks=0;
    curve.onEdit=[&](const auto&,const auto&){++edits;};
    bool ok=true;
    WorkspaceEvents events;
    events.onOpened=[&]{ok=w.floatPanel(2) && w.dockPanel(2,1,Placement::right);};
    events.onTick=[&]{
        if (++ticks==3) ok=ok && dragInSurface(state,18,28,63);
        if (edits || !ok || ticks>50) w.requestClose();
    };
    return w.run({{1,2}},events)==0 && ok && edits==1 && curve.value().handles()[0].y<1.5;
}
void postShortcut(NativeHandle h,char key) {
#ifdef _WIN32
    auto child=static_cast<HWND>(h.view);
    SetFocus(child);
    BYTE state[256]{};
    GetKeyboardState(state);
    state[VK_CONTROL]=state[VK_LCONTROL]=0x80;
    state[VK_MENU]=state[VK_SHIFT]=0;
    SetKeyboardState(state);
    PostMessageW(child,WM_KEYDOWN,key,1);
#elif defined(__APPLE__)
    auto* window=((__bridge NSView*)h.view).window;
    auto* text=key=='S' ? @"\u044b" : [NSString stringWithFormat:@"%c",key-'A'+'a'];
    auto* event=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:NSEventModifierFlagCommand timestamp:0 windowNumber:window.windowNumber context:nil
        characters:text charactersIgnoringModifiers:text isARepeat:NO keyCode:0];
    [NSApp postEvent:event atStart:NO];
#else
    auto* d=static_cast<Display*>(h.display);
    XSetInputFocus(d,h.xid,RevertToParent,CurrentTime);
    XEvent event{};
    event.xkey.type=KeyPress; event.xkey.display=d; event.xkey.window=h.xid;
    event.xkey.root=DefaultRootWindow(d); event.xkey.state=ControlMask;
    event.xkey.keycode=XKeysymToKeycode(d,XK_a+key-'A'); event.xkey.same_screen=True;
    XSendEvent(d,h.xid,False,KeyPressMask,&event); XFlush(d);
#endif
}
void closeWindow(NativeHandle h) {
#ifdef _WIN32
    PostMessageW(reinterpret_cast<HWND>(parent(h)),WM_CLOSE,0,0);
#elif defined(__APPLE__)
    [((__bridge NSView*)h.view).window performClose:nil];
#else
    auto* d=static_cast<Display*>(h.display);
    XEvent event{};
    event.xclient.type=ClientMessage; event.xclient.display=d; event.xclient.window=parent(h);
    event.xclient.message_type=XInternAtom(d,"WM_PROTOCOLS",False); event.xclient.format=32;
    event.xclient.data.l[0]=XInternAtom(d,"WM_DELETE_WINDOW",False);
    XSendEvent(d,event.xclient.window,False,0,&event); XFlush(d);
#endif
}
bool checkCommands() {
    Workspace w(L"Workspace commands and close");
    NativePanel p;
    NativeHandle child{};
    int destroyed=0, closing=0, floatingRequests=0, appRequests=0, ticks=0;
    bool ok=true, dirty=true, saved=false, timedOut=false;
    std::string invoked;
    p.onCreate=[&](const NativeViewport& s){child=s.handle;};
    p.onDestroy=[&](NativeHandle){++destroyed;};
    NativePanel other; other.onDestroy=p.onDestroy;
    if (!w.addPanel({1,L"Editor",other}) || !w.addPanel({2,L"Tool",p})) return false;
    if (!w.setCommands({{{L's'},[&]{invoked+='S'; saved=true;}},
                        {{L'Z'},[&]{invoked+='Z';}},
                        {{L'Y'},[&]{invoked+='Y'; ok &= !w.requestClose();}}})) return false;
    if (w.setCommands({{{L'Z'},[]{}},{{L'z'},[]{}}})) return false;
    WorkspaceEvents events;
    events.frameIntervalMs=10;
    events.onOpened=[&]{ok &= w.floatPanel(2);};
    events.onCloseRequest=[&](CloseRequest r) {
        if (timedOut) return CloseDecision::exitWorkspace;
        ok &= !w.requestClose() && dirty && !destroyed && !closing;
        if (r.source==CloseSource::application) {
            ++appRequests; ok &= r.exitsWorkspace; return CloseDecision::cancel;
        }
        ok &= r.source==CloseSource::floatingWindow && !r.exitsWorkspace;
        if (++floatingRequests==1) return CloseDecision::cancel;
        dirty=false; return CloseDecision::exitWorkspace;
    };
    events.onTick=[&]{
        if (++ticks==2) for (auto key:std::string("SZY")) postShortcut(child,key);
        if (ticks==6 || ticks==12) {ok &= w.isPanelVisible(2) && dirty; closeWindow(child);}
        if (ticks>100) {timedOut=true; w.requestClose();}
    };
    events.onClosing=[&]{++closing; ok &= destroyed==0;};
#ifdef _WIN32
    BYTE before[256]; GetKeyboardState(before);
#endif
    const int result=w.run({{1,2}},events);
#ifdef _WIN32
    SetKeyboardState(before);
#endif
    ok &= result==0 && !timedOut && !dirty && saved && invoked=="SZY" && appRequests==1 &&
          floatingRequests==2 && closing==1 && destroyed==2;
    if (!ok) std::fprintf(stderr,"commands=%s app=%d floating=%d closing=%d destroyed=%d ticks=%d\n",
                          invoked.c_str(),appRequests,floatingRequests,closing,destroyed,ticks);
    return ok;
}
bool closeDuringLayoutChange(bool reset) {
    using namespace std::chrono;
    const auto path=std::filesystem::temp_directory_path() /
        ("xn-close-"+std::to_string(steady_clock::now().time_since_epoch().count())+".layout");
    bool ok=true;
    for (bool restart : {false,true}) {
        Workspace w(L"Close during layout change");
        NativePanel main, inspector;
        NativeHandle a{},b{};
        main.onCreate=[&](auto& v){a=v.handle;};
        inspector.onCreate=[&](auto& v){b=v.handle;};
        if (!w.addPanel({1,L"Main",main}) || !w.addPanel({2,L"Inspector",inspector}) || !w.setLayoutFile(path)) return false;
        int ticks=0, requests=0;
        WorkspaceEvents events;
        events.onOpened=[&]{
            ok &= parent(a)!=0 && parent(a)==parent(b);
            if (restart) w.requestClose();
            else ok &= w.floatPanel(2) && parent(a)!=parent(b);
        };
        events.onCloseRequest=[&](CloseRequest r) {
            if (r.source==CloseSource::floatingWindow) {
                ++requests;
                ok &= reset ? w.resetLayout() : w.dockPanel(2,1,Placement::tabs);
            }
            return CloseDecision::proceed;
        };
        events.onTick=[&]{
            if (++ticks==2) closeWindow(b);
            if (requests || ticks>50) {
                ok &= requests==1 && parent(a)==parent(b);
                w.requestClose();
            }
        };
        // A corrupt saved layout would fall back to two distinct windows on restart.
        ok &= (restart ? w.run({{1},{2}},events) : w.run({{1,2}},events))==0;
        ok &= requests==(restart ? 0 : 1);
    }
    std::error_code ignored;
    std::filesystem::remove(path,ignored);
    if (!ok) std::fprintf(stderr,"close during %s failed\n",reset ? "reset" : "redock");
    return ok;
}
#ifndef _WIN32
bool slowFrame() {
    Workspace w(L"Over-budget frames");
    NativePanel panel;
    int ticks=0,frames=0,commands=0;
    panel.onFrame=[&](auto& v) {
        if (++frames==3) postShortcut(v.handle,'S');
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    };
    if (!w.addPanel({1,L"Viewport",panel}) ||
        !w.setCommands({{{L'S'},[&]{++commands; w.requestClose();}}})) return false;
    WorkspaceEvents events;
    events.frameIntervalMs=1;
    events.onTick=[&]{if (++ticks>120) w.requestClose();};
    int result=w.run({{1}},events);
    if (!commands) std::fprintf(stderr,"Input starved during %d frames\n",frames);
    return !result && commands==1 && ticks<=120;
}
#endif
bool check() {
    Workspace w(L"Native viewport contract");
    NativeViewport state;
    int created=0, destroyed=0, frames=0, hiddenAt=0, ticks=0, width=0;
    std::uintptr_t original=0;
    bool ok=true;
    NativePanel p;
    p.onCreate=[&](const NativeViewport& s){ state=s; original=parent(s.handle); ++created; };
    p.onChange=[&](const NativeViewport& s){ state=s; };
    p.onFrame=[&](const NativeViewport& s){ ++frames; ok &= s.visible && s.width>0 && s.height>0 && s.scale>0 && matchesClient(s); };
    p.onDestroy=[&](NativeHandle h){ ++destroyed; ok &= parent(h)!=0; };
    if (!w.addPanel({1,L"Viewport",p}) || !w.addPanel({2,L"Other",NativePanel{}})) return false;
    WorkspaceEvents events;
    events.frameIntervalMs=10;
    events.onTick=[&]{
        switch (++ticks) {
        case 2: width=state.width; ok &= frames>0 && original && w.floatPanel(1); break;
        case 3: ok &= parent(state.handle)!=original && created==1 && w.dockPanel(1,2,Placement::right); break;
        case 4: ok &= parent(state.handle)==original && state.width>0 && state.width<width;
                hiddenAt=frames; ok &= w.setPanelVisible(1,false); break;
        case 7: ok &= frames==hiddenAt && !state.visible && w.setPanelVisible(1,true); break;
        case 9: ok &= frames>hiddenAt && state.visible && w.requestClose(); break;
        }
    };
    const auto result=w.run({{1,2}},events);
    if (!(ok && !result && created==1 && destroyed==1 && ticks==9))
        std::fprintf(stderr,"ok=%d result=%d created=%d destroyed=%d ticks=%d frames=%d width=%d\n",
                     ok,result,created,destroyed,ticks,frames,width);
    if (!(ok && !result && created==1 && destroyed==1 && ticks==9)) return false;
#ifndef _WIN32
    if (!slowFrame()) return false;
#endif
    return closeDuringLayoutChange(true) && closeDuringLayoutChange(false);
}
}
int main() {
#ifdef _WIN32
    return win32test::onDesktop([](std::wstring&){
        win32test::require(check(),"native viewport contract"); win32test::require(checkTree(),"keyed tree native drag");
        win32test::require(checkSurface(),"native keyboard events and raster overlay");
        win32test::require(checkCurve(),"native curve handle drag");
        win32test::require(checkCommands(),"workspace command and close contract");
    });
#elif defined(__APPLE__)
    @autoreleasepool { return check() && checkTree() && checkSurface() && checkCurve() && checkCommands() ? 0 : 1; }
#else
    return check() && checkTree() && checkSurface() && checkCurve() && checkCommands() ? 0 : 1;
#endif
}
