#include "xn/dock.hpp"
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#ifdef __APPLE__
#import <AppKit/AppKit.h>
#else
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#endif

namespace {
using namespace xn::dock;
struct Frame { int x,y,w,h; };
#ifdef __APPLE__
NSWindow* host(NativeHandle h) { return ((__bridge NSView*)h.view).window; }
Frame frame(NativeHandle h) {
    auto r=host(h).frame;
    return {int(r.origin.x),int(r.origin.y),int(r.size.width),int(r.size.height)};
}
void move(NativeHandle h, Frame r) {
    [host(h) setFrame:NSMakeRect(r.x,r.y,r.w,r.h) display:YES];
}
void dragDivider(NativeHandle left,NativeHandle right) {
    auto* a=(__bridge NSView*)left.view; auto* b=(__bridge NSView*)right.view; auto* root=a.superview;
    const auto gap=NSMinX(b.frame)-NSMaxX(a.frame);
    auto mouse=[&](NSEventType type,CGFloat x) {
        return [NSEvent mouseEventWithType:type location:[root convertPoint:NSMakePoint(x,46) toView:nil]
            modifierFlags:0 timestamp:0 windowNumber:root.window.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
    };
    const CGFloat start=NSMaxX(a.frame)+gap/2, end=(NSWidth(root.bounds)-gap)/3+gap/2;
    [root mouseDown:mouse(NSEventTypeLeftMouseDown,start)];
    [root mouseDragged:mouse(NSEventTypeLeftMouseDragged,end)];
    [root mouseUp:mouse(NSEventTypeLeftMouseUp,end)];
}
bool canZoom(NativeHandle) {return true;}
bool isZoomed(NativeHandle h) {return host(h).zoomed;}
void zoom(NativeHandle h,bool want) {if (isZoomed(h)!=want) [host(h) zoom:nil];}
#else
::Window host(NativeHandle h) {
    ::Window root{},p{},*children=nullptr;
    unsigned n=0;
    XQueryTree(static_cast<Display*>(h.display),h.xid,&root,&p,&children,&n);
    if (children) XFree(children);
    return p;
}
Frame frame(NativeHandle h) {
    auto* d=static_cast<Display*>(h.display);
    const auto w=host(h);
    XWindowAttributes a{}; XGetWindowAttributes(d,w,&a);
    ::Window child{};
    int x,y; XTranslateCoordinates(d,w,a.root,0,0,&x,&y,&child);
    return {x,y,a.width,a.height};
}
void move(NativeHandle h, Frame r) {
    auto* d=static_cast<Display*>(h.display);
    XMoveResizeWindow(d,host(h),r.x,r.y,r.w,r.h); XSync(d,False);
}
void dragDivider(NativeHandle left,NativeHandle right) {
    auto* d=static_cast<Display*>(left.display);
    const auto window=host(left);
    XWindowAttributes a{},b{};
    XGetWindowAttributes(d,left.xid,&a); XGetWindowAttributes(d,right.xid,&b);
    const int gap=b.x-a.x-a.width, start=a.x+a.width+gap/2, end=(a.width+b.width)/3+gap/2;
    auto mouse=[&](int type,long mask,int x) {
        XEvent e{}; auto& event=e.xbutton;
        event.type=type; event.display=d; event.window=window; event.root=a.root; event.x=x; event.y=46;
        ::Window ignored;
        XTranslateCoordinates(d,window,a.root,x,46,&event.x_root,&event.y_root,&ignored);
        event.button=Button1; event.same_screen=True;
        XSendEvent(d,window,False,mask,&e);
    };
    mouse(ButtonPress,ButtonPressMask,start); mouse(MotionNotify,Button1MotionMask,end);
    mouse(ButtonRelease,ButtonReleaseMask,end); XFlush(d);
}
std::vector<unsigned long> property(Display* d,::Window w,const char* name,Atom type) {
    Atom actual{};int format=0;unsigned long count=0,left=0;unsigned char* raw=nullptr;
    std::vector<unsigned long> values;
    if (XGetWindowProperty(d,w,XInternAtom(d,name,False),0,100,False,type,&actual,&format,&count,&left,&raw)==Success &&
        raw && actual==type && format==32) {
        auto* p=reinterpret_cast<unsigned long*>(raw);values.assign(p,p+count);
    }
    if (raw) XFree(raw);
    return values;
}
bool canZoom(NativeHandle h) {
    auto* d=static_cast<Display*>(h.display);
    return !property(d,DefaultRootWindow(d),"_NET_SUPPORTING_WM_CHECK",XA_WINDOW).empty();
}
bool isZoomed(NativeHandle h) {
    auto* d=static_cast<Display*>(h.display);
    auto states=property(d,host(h),"_NET_WM_STATE",XA_ATOM);
    auto has=[&](const char* name){return std::find(states.begin(),states.end(),XInternAtom(d,name,False))!=states.end();};
    return has("_NET_WM_STATE_MAXIMIZED_VERT") && has("_NET_WM_STATE_MAXIMIZED_HORZ");
}
void zoom(NativeHandle h,bool want) {
    auto* d=static_cast<Display*>(h.display); XEvent e{};
    e.xclient.type=ClientMessage; e.xclient.window=host(h); e.xclient.format=32;
    e.xclient.message_type=XInternAtom(d,"_NET_WM_STATE",False); e.xclient.data.l[0]=want;
    e.xclient.data.l[1]=XInternAtom(d,"_NET_WM_STATE_MAXIMIZED_VERT",False);
    e.xclient.data.l[2]=XInternAtom(d,"_NET_WM_STATE_MAXIMIZED_HORZ",False); e.xclient.data.l[3]=1;
    XSendEvent(d,DefaultRootWindow(d),False,SubstructureNotifyMask|SubstructureRedirectMask,&e); XFlush(d);
}
#endif
std::string read(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
int check(const std::string& phase,const std::filesystem::path& path) {
    Workspace w(L"Desktop restart");
    std::array<NativeViewport,6> panels{};
    for (int id=1; id<=5; ++id) {
        NativePanel panel;
        panel.onCreate=panel.onChange=[&,id](const NativeViewport& v){panels[id]=v;};
        if (!w.addPanel({id,L"Panel",panel})) return 1;
    }
    if (!w.setLayoutFile(path)) return 1;
    const auto previous=read(path);
    bool ok=true, veto=false;
    auto expect=[&](bool valid,const char* why){if (!valid) {std::cerr<<phase<<": "<<why<<'\n';ok=false;}};
    int ticks=0;
    WorkspaceEvents events;
    events.frameIntervalMs=15;
    events.onCloseRequest=[&](CloseRequest){return veto ? CloseDecision::cancel : CloseDecision::proceed;};
    events.onTick=[&]{
        ++ticks;
        if (phase=="zoom" || phase=="unzoom") {
            const auto h=panels[1].handle;
            if (!canZoom(h)) {w.requestClose();return;}
            if (phase=="zoom" && ticks==4) move(h,{106,130,482,315});
            if (ticks==10) {
                if (phase=="zoom") {
                    auto r=frame(h);
                    std::ofstream out(path.parent_path()/"normal");
                    out<<r.x<<' '<<r.y<<' '<<r.w<<' '<<r.h<<'\n'; expect(out.good(),"remember normal bounds");
                } else expect(isZoomed(h),"reopened maximized");
                zoom(h,phase=="zoom");
            }
            if (ticks==26) {
                if (phase=="zoom") expect(isZoomed(h),"maximize before save");
                else {
                    auto r=frame(h); Frame n{};
                    std::ifstream in(path.parent_path()/"normal"); in>>n.x>>n.y>>n.w>>n.h;
                    expect(in.good() && !isZoomed(h) && std::abs(n.x-r.x)<=1 && std::abs(n.y-r.y)<=1 &&
                           n.w==r.w && n.h==r.h,"normal bounds after unmaximize");
                }
                w.requestClose();
            }
            return;
        }
        if (ticks==3 && phase=="create") {
            expect(w.dockPanel(2,1,Placement::right) && w.floatPanel(4) && w.floatPanel(5),"split and float");
            expect(w.setPanelVisible(3,false) && w.setPanelVisible(3,true),"activate tab 3");
        }
        if (ticks==8 && phase=="create") {
            dragDivider(panels[3].handle,panels[2].handle);
            move(panels[4].handle,{120,160,452,308}); move(panels[5].handle,{175,195,367,290});
        }
        if (ticks==15 && phase=="create") {
            std::ofstream out(path.parent_path().parent_path()/"frames");
            for (auto id:{4,5}) {auto r=frame(panels[id].handle); out<<r.x<<' '<<r.y<<' '<<r.w<<' '<<r.h<<'\n';}
            expect(out.good() && w.setPanelVisible(5,false),"hide positioned window");
        }
        if (ticks==6 && phase=="restore") {
            expect(panels[3].visible && panels[2].visible && !panels[1].visible && w.isPanelVisible(1),"active tab and split");
            expect(panels[3].width>0 && std::abs(2*panels[3].width-panels[2].width)<9,"restored split ratio");
            expect(panels[4].visible && !panels[5].visible && !w.isPanelVisible(5),"visible and hidden floating panels");
            expect(host(panels[4].handle)!=host(panels[3].handle) && host(panels[4].handle)!=host(panels[5].handle),
                   "separate native hosts");
            expect(w.setPanelVisible(5,true),"reopen hidden window");
            veto=true;
            expect(!w.requestClose() && read(path)==previous,"cancel leaves saved bytes intact");
            veto=false;
        }
        if (ticks==14 && phase=="restore") {
            std::ifstream in(path.parent_path().parent_path()/"frames");
            for (auto id:{4,5}) {
                Frame want{}; in>>want.x>>want.y>>want.w>>want.h;
                const auto got=frame(panels[id].handle);
                expect(in.good() && std::abs(want.x-got.x)<=1 && std::abs(want.y-got.y)<=1 &&
                       want.w==got.w && want.h==got.h && panels[id].visible,"native position and size");
                if (!ok) std::cerr<<id<<" expected "<<want.x<<','<<want.y<<' '<<want.w<<'x'<<want.h
                                  <<" got "<<got.x<<','<<got.y<<' '<<got.w<<'x'<<got.h<<'\n';
            }
        }
        if (ticks==5 && (phase=="invalid" || phase=="error")) {
            expect(panels[1].visible && !panels[4].visible && host(panels[1].handle)==host(panels[4].handle),
                   "invalid or absent layout uses initial window");
        }
        if (ticks>=20) w.requestClose();
    };
    const int rc=w.run({},events);
    expect(phase=="error" ? rc!=0 : rc==0,"save result");
    return ok ? 0 : 1;
}
}
int main(int argc,char** argv) {
    if (argc!=3) return 2;
#ifdef __APPLE__
    @autoreleasepool {return check(argv[1],argv[2]);}
#else
    return check(argv[1],argv[2]);
#endif
}
