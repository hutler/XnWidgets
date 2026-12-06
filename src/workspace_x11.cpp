#include "workspace_desktop_host.hpp"
#include "workspace_layout_x11.hpp"
#include "x11_connection.hpp"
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
class XCanvas final : public Canvas {
    Display* d_; Drawable target_; GC gc_; XftDraw* draw_; XftFont* font_; double scale_;
    std::map<ui::Color,XftColor> colors_;
    int px(int value) const { return int(std::lround(value*scale_)); }
    XftColor& color(ui::Color value) {
        auto [it,added]=colors_.try_emplace(value);
        if (added) {
            XRenderColor c{static_cast<unsigned short>((value>>16&255)*257),
                           static_cast<unsigned short>((value>>8&255)*257),static_cast<unsigned short>((value&255)*257),65535};
            XftColorAllocValue(d_,DefaultVisual(d_,DefaultScreen(d_)),DefaultColormap(d_,DefaultScreen(d_)),&c,&it->second);
        }
        return it->second;
    }
public:
    XCanvas(Display* d,Drawable target,GC gc,XftFont* font,double scale) :
        d_(d),target_(target),gc_(gc),draw_(XftDrawCreate(d,target,DefaultVisual(d,DefaultScreen(d)),DefaultColormap(d,DefaultScreen(d)))),
        font_(font),scale_(scale) {}
    ~XCanvas() {
        if (draw_) XftDrawDestroy(draw_);
        for (auto& entry:colors_) XftColorFree(d_,DefaultVisual(d_,DefaultScreen(d_)),DefaultColormap(d_,DefaultScreen(d_)),&entry.second);
    }
    void fill(int x,int y,int w,int h,ui::Color c) override {
        if (w<=0 || h<=0) return;
        XSetForeground(d_,gc_,color(c).pixel);
        XFillRectangle(d_,target_,gc_,px(x),px(y),px(x+w)-px(x),px(y+h)-px(y));
    }
    void text(int x,int y,int w,int h,std::wstring_view value,ui::Color c) override {
        if (!draw_ || !font_ || w<=0 || h<=0) return;
        auto label=utf8(std::wstring(value));
        XRectangle clip{short(px(x)),short(px(y)),static_cast<unsigned short>(px(w)),static_cast<unsigned short>(px(h))};
        XftDrawSetClipRectangles(draw_,0,0,&clip,1);
        XftDrawStringUtf8(draw_,&color(c),font_,px(x),px(y)+(px(h)-font_->height)/2+font_->ascent,
                          reinterpret_cast<const FcChar8*>(label.data()),label.size());
    }
    void line(int x,int y,int endX,int endY,ui::Color c) override {
        XSetForeground(d_,gc_,color(c).pixel); XDrawLine(d_,target_,gc_,px(x),px(y),px(endX),px(endY));
    }
};
class X11Host final : public DesktopHost {
    struct Host { ::Window window; std::vector<DesktopTab> tabs; bool shown=false; X11FrameState frame; };
    struct Child {
        ::Window window; int host; Surface* surface; ui::Palette palette; Time down=0; int downX=0,downY=0;
        MouseButton lastButton=MouseButton::none;
    };
    Display* display_;
    X11Placement placement_;
    int dpi() const { return std::clamp(int(std::lround(96*scale_)),48,960); }
    int screen_;
    Atom close_, protocol_;
    GC gc_;
    XftFont* font_;
    std::map<int,Host> hosts_;
    std::map<PanelId,Child> children_;
    double scale_=1;
    void paintChild(Child& child) {
        XWindowAttributes a{};
        if (!child.surface || !XGetWindowAttributes(display_,child.window,&a) || a.map_state!=IsViewable) return;
        auto buffer=XCreatePixmap(display_,child.window,a.width,a.height,a.depth);
        XCanvas canvas(display_,buffer,gc_,font_,scale_);
        canvas.fill(0,0,int(std::ceil(a.width/scale_)),int(std::ceil(a.height/scale_)),child.palette.surface);
        child.surface->paint(canvas,int(a.width/scale_),int(a.height/scale_),child.palette);
        XCopyArea(display_,buffer,child.window,gc_,0,0,a.width,a.height,0,0); XFreePixmap(display_,buffer);
    }
    void childEvent(Child& child,XEvent& e) {
        if (e.type==Expose) {if (!e.xexpose.count) paintChild(child); return;}
        SurfaceInput input{InputKind::cancel};
        XWindowAttributes a{}; XGetWindowAttributes(display_,child.window,&a);
        input.width=int(a.width/scale_); input.height=int(a.height/scale_);
        unsigned flags=0;
        if (e.type==ButtonPress || e.type==ButtonRelease) {
            const auto& b=e.xbutton;
            flags=b.state; input.x=int(b.x/scale_); input.y=int(b.y/scale_);
            if (b.button==Button4 || b.button==Button5) {
                if (e.type==ButtonRelease) return;
                input.kind=InputKind::wheel; input.wheel=b.button==Button4 ? 1 : -1;
            } else {
                input.button=b.button==Button1 ? MouseButton::primary : b.button==Button2 ? MouseButton::middle : MouseButton::secondary;
                input.kind=e.type==ButtonPress ? InputKind::down : InputKind::up;
                if (e.type==ButtonPress) {
                    XSetInputFocus(display_,child.window,RevertToParent,b.time);
                    if (child.down && b.time-child.down<350 && child.lastButton==input.button &&
                        std::abs(input.x-child.downX)+std::abs(input.y-child.downY)<5) {
                        input.kind=InputKind::doubleClick; child.down=0;
                    } else child.down=b.time;
                    child.downX=input.x; child.downY=input.y; child.lastButton=input.button;
                }
            }
        } else if (e.type==MotionNotify) {
            input.kind=InputKind::move; flags=e.xmotion.state;
            input.x=int(e.xmotion.x/scale_); input.y=int(e.xmotion.y/scale_);
        } else if (e.type==KeyPress) {
            flags=e.xkey.state; input.kind=InputKind::key;
            auto sym=XLookupKeysym(&e.xkey,0);
            if (sym>=XK_a && sym<=XK_z) input.key=static_cast<Key>('A'+sym-XK_a);
            else switch(sym) {
                case XK_Escape: input.key=Key::escape; break; case XK_Delete: input.key=Key::erase; break;
                case XK_Left: input.key=Key::left; break; case XK_Right: input.key=Key::right; break;
                case XK_Up: input.key=Key::up; break; case XK_Down: input.key=Key::down; break;
                case XK_Home: input.key=Key::home; break; case XK_End: input.key=Key::end; break;
                case XK_Return: input.key=Key::enter; break; case XK_Insert: input.key=Key::insert; break;
                case XK_BackSpace: input.key=Key::backspace; break; case XK_space: input.key=Key::space; break;
                case XK_Tab: input.key=Key::tab; break;
            }
        } else if (e.type!=FocusOut && e.type!=UnmapNotify) return;
        input.ctrl=flags&ControlMask; input.shift=flags&ShiftMask;
        auto* surface=child.surface;
        bool handled=surface->onInput && surface->onInput(input);
        if (!handled && input.kind==InputKind::down && input.button==MouseButton::primary && surface->onPress) {
            surface->onPress(input.x,input.y,input.width,input.height); handled=true;
        }
        if (handled) paintChild(child);
    }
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
    bool shortcut(XKeyEvent& event) {
        if (!events.command) return false;
        auto sym=XLookupKeysym(&event,0);
        if (sym>=XK_a && sym<=XK_z) sym+=XK_A-XK_a;
        if (!((sym>=XK_A && sym<=XK_Z) || (sym>=XK_0 && sym<=XK_9))) return false;
        auto window=event.window;
        while (window && window!=DefaultRootWindow(display_)) {
            for (const auto& entry:hosts_) if (entry.second.window==window)
                return events.command({static_cast<wchar_t>(sym),bool(event.state&ControlMask),
                                       bool(event.state&Mod1Mask),bool(event.state&ShiftMask)});
            ::Window root{},p{},*kids=nullptr;
            unsigned n=0;
            if (!XQueryTree(display_,window,&root,&p,&kids,&n)) return false;
            if (kids) XFree(kids);
            window=p;
        }
        return false;
    }
    void dispatch(XEvent& e) {
        if (e.type==KeyPress && shortcut(e.xkey)) return;
        for (auto& [id,child]:children_) if (child.window==e.xany.window && child.surface) {
            childEvent(child,e); return;
        }
        auto it=std::find_if(hosts_.begin(),hosts_.end(),[&](const auto& h){return h.second.window==e.xany.window;});
        if (it==hosts_.end()) return;
        const int id=it->first;
        if (e.type==ClientMessage && e.xclient.message_type==protocol_ && Atom(e.xclient.data.l[0])==close_) {
            if (events.close) events.close(id);
        } else if (e.type==ConfigureNotify) {
            placement_.rememberNormal(it->second.window,it->second.frame);
            if (events.resized) events.resized(id);
        }
        else if (e.type==Expose && !e.xexpose.count) paint(it->second);
        else if (e.type==ButtonPress && e.xbutton.button==Button1 && events.press)
            events.press(id,{e.xbutton.x,e.xbutton.y});
        else if (e.type==MotionNotify && events.motion)
            events.motion(id,{e.xmotion.x,e.xmotion.y});
        else if (e.type==ButtonRelease && e.xbutton.button==Button1 && events.release)
            events.release({e.xbutton.x_root,e.xbutton.y_root});
        else if (e.type==KeyPress && XLookupKeysym(&e.xkey,0)==XK_Escape && events.cancel) events.cancel();
    }
public:
    explicit X11Host(Display* display) : display_(display),placement_(display),screen_(DefaultScreen(display)),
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
        XSelectInput(display_,w,StructureNotifyMask|ExposureMask|ButtonPressMask|ButtonReleaseMask|Button1MotionMask|KeyPressMask);
        auto& host=hosts_.emplace(id,Host{w,{}}).first->second;
        placement_.rememberNormal(w,host.frame);
        return true;
    }
    void destroyHost(int id) override { XDestroyWindow(display_,hosts_.at(id).window); hosts_.erase(id); }
    void showHost(int id,bool shown) override {
        auto& host=hosts_.at(id);
        if (host.shown==shown) return;
        host.shown=shown;
        if (shown) {
            if (host.frame.hidden) placement_.position(host.window,host.frame,*host.frame.hidden,dpi(),false);
            host.frame.hidden.reset();
            XMapWindow(display_,host.window);
        } else {
            host.frame.hidden=captureFrame(id);
            XUnmapWindow(display_,host.window);
        }
    }
    std::optional<WindowFrame> captureFrame(int id) const override {
        const auto& host=hosts_.at(id);
        return placement_.capture(host.window,host.frame,dpi());
    }
    bool positionHost(int id,const WindowFrame& frame) override {
        auto& host=hosts_.at(id);
        return placement_.position(host.window,host.frame,frame,dpi(),host.shown);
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
    bool createChild(PanelId panel,int host,Surface* surface,ui::Palette palette) override {
        const auto w=XCreateSimpleWindow(display_,hosts_.at(host).window,0,0,1,1,0,0,0);
        if (!w) return false;
        if (surface) XSelectInput(display_,w,ExposureMask|ButtonPressMask|ButtonReleaseMask|KeyPressMask|
                                   PointerMotionMask|FocusChangeMask|StructureNotifyMask);
        else XSelectInput(display_,w,KeyPressMask);
        children_.emplace(panel,Child{w,host,surface,palette}); return true;
    }
    void place(PanelId panel,int host,Rect r,bool show) override {
        auto& child=children_.at(panel);
        if (child.host!=host) {
            XReparentWindow(display_,child.window,hosts_.at(host).window,r.x,r.y);
            child.host=host;
        }
        if (!show || r.w<=0 || r.h<=0) XUnmapWindow(display_,child.window);
        else {
            XMoveResizeWindow(display_,child.window,r.x,r.y,r.w,r.h); XMapWindow(display_,child.window);
            if (child.surface) paintChild(child);
        }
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
    Display* display=desktop::openX11Connection();
    if (!display) return {};
    return std::make_unique<X11Host>(display);
}
}
