#include "workspace_desktop_host.hpp"
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <poll.h>
#include <algorithm>
#include <codecvt>
#include <locale>
#include <map>
#include <climits>
#include <cstdlib>

namespace xn::dock::detail {
namespace {
std::string utf8(const std::wstring& text) { return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(text); }
class X11Host final : public DesktopHost {
    struct Host { ::Window window; std::vector<DesktopTab> tabs; bool shown=false; };
    struct Child { ::Window window; int host; };
    Display* display_;
    int screen_;
    Atom close_, protocol_;
    GC gc_;
    XftFont* font_;
    std::map<int,Host> hosts_;
    std::map<PanelId,Child> children_;
    double scale_=1;
    void paint(Host& host) {
        XftDraw* draw=XftDrawCreate(display_,host.window,DefaultVisual(display_,screen_),DefaultColormap(display_,screen_));
        XftColor ink{};
        bool haveInk=draw && font_ && XftColorAllocName(display_,DefaultVisual(display_,screen_),DefaultColormap(display_,screen_),"white",&ink);
        for (const auto& tab:host.tabs) {
            const auto r=tab.bounds;
            XSetForeground(display_,gc_,tab.active ? 0x356a70 : 0x36393e);
            XFillRectangle(display_,host.window,gc_,r.x,r.y,r.w,r.h);
            if (haveInk && r.w>4) {
                XRectangle clip{static_cast<short>(r.x),static_cast<short>(r.y),
                                static_cast<unsigned short>(r.w),static_cast<unsigned short>(r.h)};
                XftDrawSetClipRectangles(draw,0,0,&clip,1);
                auto label=utf8(tab.title);
                XftDrawStringUtf8(draw,&ink,font_,r.x+5,r.y+19,reinterpret_cast<const FcChar8*>(label.data()),label.size());
            }
        }
        if (haveInk) XftColorFree(display_,DefaultVisual(display_,screen_),DefaultColormap(display_,screen_),&ink);
        if (draw) XftDrawDestroy(draw);
    }
    void dispatch(XEvent& e) {
        auto it=std::find_if(hosts_.begin(),hosts_.end(),[&](const auto& h){return h.second.window==e.xany.window;});
        if (it==hosts_.end()) return;
        const int id=it->first;
        if (e.type==ClientMessage && e.xclient.message_type==protocol_ && Atom(e.xclient.data.l[0])==close_) {
            if (events.close) events.close(id);
        } else if (e.type==ConfigureNotify && events.resized) events.resized(id);
        else if (e.type==Expose && !e.xexpose.count) paint(it->second);
        else if (e.type==ButtonPress && e.xbutton.button==Button1 && events.press)
            events.press(id,{e.xbutton.x,e.xbutton.y});
        else if (e.type==ButtonRelease && e.xbutton.button==Button1 && events.release)
            events.release({e.xbutton.x_root,e.xbutton.y_root});
        else if (e.type==KeyPress && XLookupKeysym(&e.xkey,0)==XK_Escape && events.cancel) events.cancel();
    }
public:
    explicit X11Host(Display* display) : display_(display),screen_(DefaultScreen(display)),
        close_(XInternAtom(display,"WM_DELETE_WINDOW",False)),protocol_(XInternAtom(display,"WM_PROTOCOLS",False)),
        gc_(XCreateGC(display,DefaultRootWindow(display),0,nullptr)),font_(XftFontOpenName(display,screen_,"sans:pixelsize=14")) {
        if (const char* value=XGetDefault(display_,"Xft","dpi")) {
            double dpi=std::strtod(value,nullptr);
            if (dpi>0 && std::isfinite(dpi)) scale_=dpi/96.;
        }
    }
    ~X11Host() override {
        if (font_) XftFontClose(display_,font_);
        XFreeGC(display_,gc_); XCloseDisplay(display_);
    }
    bool createHost(int id,const std::wstring& title) override {
        ::Window w=XCreateSimpleWindow(display_,DefaultRootWindow(display_),50+(id%6)*35,60+(id%6)*32,
                                        760,520,0,0,0x292c30);
        if (!w) return false;
        auto label=utf8(title);
        XStoreName(display_,w,label.c_str());
        XChangeProperty(display_,w,XInternAtom(display_,"_NET_WM_NAME",False),XInternAtom(display_,"UTF8_STRING",False),
                        8,PropModeReplace,reinterpret_cast<const unsigned char*>(label.data()),label.size());
        XSetWMProtocols(display_,w,&close_,1);
        XSelectInput(display_,w,StructureNotifyMask|ExposureMask|ButtonPressMask|ButtonReleaseMask|KeyPressMask);
        hosts_.emplace(id,Host{w,{}}); return true;
    }
    void destroyHost(int id) override { XDestroyWindow(display_,hosts_.at(id).window); hosts_.erase(id); }
    void showHost(int id,bool shown) override {
        auto& host=hosts_.at(id);
        if (host.shown==shown) return;
        host.shown=shown;
        if (shown) XMapWindow(display_,host.window); else XUnmapWindow(display_,host.window);
    }
    Rect bounds(int id) const override {
        XWindowAttributes a{}; XGetWindowAttributes(display_,hosts_.at(id).window,&a); return {0,0,a.width,a.height};
    }
    Point fromScreen(int id,Point p) const override {
        ::Window ignored;
        XTranslateCoordinates(display_,DefaultRootWindow(display_),hosts_.at(id).window,p.x,p.y,&p.x,&p.y,&ignored);
        return p;
    }
    int hostAt(Point p) const override {
        const auto root=DefaultRootWindow(display_);
        auto window=root;
        ::Window child{};
        int x,y;
        while (XTranslateCoordinates(display_,root,window,p.x,p.y,&x,&y,&child) && child) {
            for (const auto& entry:hosts_) if (entry.second.window==child) return entry.first;
            window=child;
        }
        return 0;
    }
    void tabs(int id,const std::vector<DesktopTab>& tabs) override {
        auto& host=hosts_.at(id); host.tabs=tabs;
        XClearWindow(display_,host.window); paint(host);
    }
    bool createChild(PanelId panel,int host) override {
        const auto w=XCreateSimpleWindow(display_,hosts_.at(host).window,0,0,1,1,0,0,0);
        if (!w) return false;
        children_.emplace(panel,Child{w,host}); return true;
    }
    void place(PanelId panel,int host,Rect r,bool show) override {
        auto& child=children_.at(panel);
        if (child.host!=host) {
            XReparentWindow(display_,child.window,hosts_.at(host).window,r.x,r.y);
            child.host=host;
        }
        if (!show || r.w<=0 || r.h<=0) XUnmapWindow(display_,child.window);
        else { XMoveResizeWindow(display_,child.window,r.x,r.y,r.w,r.h); XMapWindow(display_,child.window); }
    }
    NativeViewport state(PanelId panel) const override {
        const auto w=children_.at(panel).window;
        XWindowAttributes a{};
        XGetWindowAttributes(display_,w,&a);
        return {{NativeBackend::x11,nullptr,display_,w},a.width,a.height,scale_,a.map_state==IsViewable};
    }
    void destroyChild(PanelId id) override { XDestroyWindow(display_,children_.at(id).window); children_.erase(id); }
    void dispatchUntil(std::chrono::steady_clock::time_point deadline) override {
        using namespace std::chrono;
        while (steady_clock::now()<deadline) {
            if (XPending(display_)) { XEvent e; XNextEvent(display_,&e); dispatch(e); }
            else {
                const auto ms=ceil<milliseconds>(deadline-steady_clock::now()).count();
                pollfd fd{ConnectionNumber(display_),POLLIN,0};
                if (poll(&fd,1,static_cast<int>(std::clamp<long long>(ms,0,INT_MAX)))<=0) break;
            }
        }
    }
};
}
std::unique_ptr<DesktopHost> openDesktopHost() {
    Display* display=XOpenDisplay(nullptr);
    if (!display) return {};
    return std::make_unique<X11Host>(display);
}
}
