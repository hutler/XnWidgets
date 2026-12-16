#include "xn/dock.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include "win32_demo.hpp"
#elif defined(__APPLE__)
#import <AppKit/AppKit.h>
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#endif

namespace {
using namespace xn::dock;
constexpr SurfaceRect patch{11,13,17,9};
struct Probe {
    int paints=0, moves=0, width=0, height=0;
    bool partial=false, accepted=true, red=false;
    double scale=0;
    std::optional<SurfaceRect> dirty;

    Surface surface(Workspace& app,PanelId id) {
        Surface s;
        s.paint=[this](Canvas& canvas,int w,int h,const xn::ui::Palette&) {
            ++paints;
            width=w; height=h; scale=canvas.pixelScale(); dirty=canvas.dirtyRect();
            // Deliberately draw past the requested bounds. The backend owns clipping.
            canvas.fill(0,0,w,h,red ? 0xee2200 : 0x112233);
        };
        s.onInput=[this,&app,id](const SurfaceInput& e) {
            if (e.kind!=InputKind::move || e.x<10 || e.x>25 || e.y<10 || e.y>25) return false;
            ++moves;
            if (partial) accepted &= app.repaint(id,patch);
            return true;
        };
        return s;
    }
    bool full() const {
        return dirty && !dirty->x && !dirty->y && dirty->width==width && dirty->height==height;
    }
};

#ifdef _WIN32
HWND host() { return FindWindowW(L"XnWidgets.Workspace",nullptr); }
bool setScale(int dpi) {
    RECT r{};
    if (!GetWindowRect(host(),&r)) return false;
    // Exercise a DPI transition on the private test desktop only.
    SendMessageW(host(),WM_DPICHANGED,MAKEWPARAM(dpi,dpi),reinterpret_cast<LPARAM>(&r));
    return InvalidateRect(host(),nullptr,FALSE)!=0;
}
bool move(double scale,int pos,bool partial) {
    auto w=host();
    int x=int(std::lround(pos*scale)),y=int(std::lround((34+pos)*scale));
    SendMessageW(w,WM_MOUSEMOVE,0,MAKELPARAM(x,y));
    RECT r{};
    if (!GetUpdateRect(w,&r,FALSE)) return false;
    return !partial || (r.left==std::floor(patch.x*scale) && r.top==std::floor((34+patch.y)*scale) &&
        r.right==std::ceil((patch.x+patch.width)*scale) && r.bottom==std::ceil((34+patch.y+patch.height)*scale));
}
#elif defined(__APPLE__)
bool move(double,int pos,bool) {
    for (NSWindow* window in NSApp.windows) if ([window.title isEqualToString:@"XnRepaintTest"]) {
        for (NSView* view in window.contentView.subviews)
            if (!view.hidden && NSMinX(view.frame)==0 && [view isKindOfClass:NSClassFromString(@"XNWorkspaceSurface")]) {
                [view mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved
                    location:[view convertPoint:NSMakePoint(pos,pos) toView:nil]
                    modifierFlags:0 timestamp:0 windowNumber:window.windowNumber context:nil
                    eventNumber:1 clickCount:0 pressure:0]];
                return true;
            }
    }
    return false;
}
#else
Display* display=nullptr;
::Window leftChild() {
    ::Window root,parent,*windows=nullptr,host=0,left=0;
    unsigned count=0;
    XQueryTree(display,DefaultRootWindow(display),&root,&parent,&windows,&count);
    for (unsigned i=0;i<count;++i) {
        char* name=nullptr;
        if (XFetchName(display,windows[i],&name) && name) {
            if (std::string(name)=="XnRepaintTest") host=windows[i];
            XFree(name);
        }
    }
    XFree(windows);
    if (!host) return 0;
    XQueryTree(display,host,&root,&parent,&windows,&count);
    for (unsigned i=0;i<count;++i) {
        XWindowAttributes a{};
        if (XGetWindowAttributes(display,windows[i],&a) && a.map_state==IsViewable && !a.x) left=windows[i];
    }
    XFree(windows);
    return left;
}
bool move(double scale,int pos,bool) {
    auto w=leftChild();
    if (!w) return false;
    XEvent e{};
    e.type=MotionNotify; e.xmotion.display=display; e.xmotion.window=w;
    e.xmotion.x=e.xmotion.y=int(std::lround(pos*scale));
    const auto sent=XSendEvent(display,w,False,PointerMotionMask,&e);
    XSync(display,False);
    return sent;
}
bool patchOnly(double scale) {
    auto w=leftChild();
    if (!w) return false;
    auto image=XGetImage(display,w,0,0,72,72,AllPlanes,ZPixmap);
    if (!image) return false;
    const auto bg=XGetPixel(image,0,0), fg=XGetPixel(image,int(14*scale),int(15*scale));
    bool ok=fg!=bg;
    for (int y=0;y<72;++y) for (int x=0;x<72;++x) {
        const bool inside=x>=std::floor(patch.x*scale) && y>=std::floor(patch.y*scale) &&
            x<std::ceil((patch.x+patch.width)*scale) && y<std::ceil((patch.y+patch.height)*scale);
        ok &= XGetPixel(image,x,y)==(inside?fg:bg);
    }
    XDestroyImage(image);
    return ok;
}
#endif

bool check(int dpi) {
    Workspace app(L"XnRepaintTest");
    Probe a,b,inactive;
    if (!app.addPanel({1,L"A",a.surface(app,1)}) || !app.addPanel({2,L"B",b.surface(app,2)}) ||
        !app.addPanel({3,L"Inactive",inactive.surface(app,3)}) || app.repaint(1)) return false;
    WorkspaceEvents events;
    int tick=0, left=0, right=0, moves=0, width=0,height=0;
    bool ok=true,done=false;
    events.onOpened=[&]{
        ok=app.dockPanel(2,1,Placement::right);
#ifdef _WIN32
        ok &= setScale(dpi);
#endif
    };
    events.onTick=[&]{
        if (!ok) {app.requestClose();return;}
        if (++tick<10 || tick%4) return;
        const int step=tick/4-3;
        const auto d=a.dirty.value_or(SurfaceRect{});
        std::printf("step=%d scale=%.3f A=%d B=%d moves=%d dirty=(%d,%d %dx%d) full=%dx%d\n",
            step,a.scale,a.paints,b.paints,a.moves,d.x,d.y,d.width,d.height,a.width,a.height);
        if (!step) {
            ok &= a.paints>0 && b.paints>0 && a.width>64 && a.height>64;
            ok &= !dpi || std::abs(a.scale-dpi/96.)<1e-6;
            ok &= !app.repaint(3) && !app.repaint(99) && !app.repaint(1,-10,0,10,4) && !app.repaint(1,0,0,0,10);
            width=a.width; height=a.height;
        } else if (step<=3) {
            ok &= a.paints>left && b.paints==right && a.moves>moves && a.accepted;
            ok &= a.width==width && a.height==height;
            ok &= d.x>=10 && d.x<=11 && d.y>=12 && d.y<=13 &&
                d.x+d.width>=28 && d.x+d.width<=29 && d.y+d.height>=22 && d.y+d.height<=23;
#if !defined(_WIN32) && !defined(__APPLE__)
            ok &= patchOnly(a.scale);
#endif
        } else if (step==4) {
            ok &= a.paints>left && a.full() && a.moves>moves && b.paints==right;
        } else if (step==5) {
            ok &= b.paints>right && b.full() && a.paints==left;
        } else {
            ok &= a.paints>left && b.paints>right && a.full() && b.full();
            done=true;
            app.requestClose(); return;
        }
        left=a.paints; right=b.paints; moves=a.moves;
        if (step<4) {
            a.partial=step<3; a.red=true;
            ok &= move(a.scale,14+step,a.partial);
        } else if (step==4) ok &= app.repaint(2);
        else app.repaint();
    };
    return app.run({{1,2,3}},events)==0 && ok && done && !app.repaint(1);
}
}

int main(int argc,char** argv) {
#ifdef _WIN32
    return win32test::onDesktop([](std::wstring&){
        for (int dpi:{120,144,168}) win32test::require(check(dpi),"fractional workspace repaint");
    });
#elif defined(__APPLE__)
    return check(0)?0:1;
#else
    display=XOpenDisplay(nullptr);
    if (!display) return 77;
    const bool ok=check(argc>1?std::atoi(argv[1]):0);
    XCloseDisplay(display);
    return ok?0:1;
#endif
}
