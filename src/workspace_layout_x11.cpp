#include "workspace_layout_x11.hpp"
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#ifdef XN_HAS_XRANDR
#include <X11/extensions/Xrandr.h>
#endif
#include <algorithm>

namespace xn::dock::detail {
namespace {
std::vector<unsigned long> property(Display* d, ::Window w, Atom name, Atom type) {
    Atom actual{};
    int format=0;
    unsigned long count=0, remaining=0;
    unsigned char* data=nullptr;
    std::vector<unsigned long> result;
    if (XGetWindowProperty(d,w,name,0,4096,False,type,&actual,&format,&count,&remaining,&data)==Success &&
        actual==type && format==32 && data) {
        auto* values=reinterpret_cast<unsigned long*>(data);
        result.assign(values,values+count);
    }
    if (data) XFree(data);
    return result;
}
Rect intersection(Rect a, Rect b) {
    const int x=std::max(a.x,b.x), y=std::max(a.y,b.y);
    return {x,y,std::max(0,std::min(a.x+a.w,b.x+b.w)-x),std::max(0,std::min(a.y+a.h,b.y+b.h)-y)};
}
}
X11Placement::X11Placement(Display* d) : display_(d),
    state_(XInternAtom(d,"_NET_WM_STATE",False)), horizontal_(XInternAtom(d,"_NET_WM_STATE_MAXIMIZED_HORZ",False)),
    vertical_(XInternAtom(d,"_NET_WM_STATE_MAXIMIZED_VERT",False)),
    workArea_(XInternAtom(d,"_NET_WORKAREA",False)), desktop_(XInternAtom(d,"_NET_CURRENT_DESKTOP",False)) {}

Rect X11Placement::workAt(Point p) const {
    const auto screens = monitors();
    for (const auto& screen : screens) if (screen.work.contains(p)) return screen.work;
    return screens.front().work;
}

std::vector<X11Placement::Monitor> X11Placement::monitors() const {
    const int screen=DefaultScreen(display_);
    const auto root=RootWindow(display_,screen);
    std::vector<Monitor> result;
#ifdef XN_HAS_XRANDR
    int major=0,minor=0;
    if (XRRQueryVersion(display_,&major,&minor) && (major>1 || (major==1 && minor>=5))) {
        int count=0;
        auto* list=XRRGetMonitors(display_,root,True,&count);
        for (int i=0;list && i<count;++i) {
            const auto& m=list[i];
            char* name=XGetAtomName(display_,m.name);
            if (name && *name && m.width>0 && m.height>0) {
                Monitor monitor{name,{m.x,m.y,m.width,m.height}};
                if (monitor.name.size()<=128) result.insert(m.primary ? result.begin() : result.end(),std::move(monitor));
            }
            if (name) XFree(name);
        }
        if (list) XRRFreeMonitors(list);
    }
#endif
    if (result.empty()) result.push_back({"X11-screen-"+std::to_string(screen),
                                          {0,0,DisplayWidth(display_,screen),DisplayHeight(display_,screen)}});
    const auto areas=property(display_,root,workArea_,XA_CARDINAL);
    const auto current=property(display_,root,desktop_,XA_CARDINAL);
    const auto desktop=current.empty() ? 0ul : current.front();
    if (desktop<areas.size()/4) {
        const auto* v=areas.data()+4*desktop;
        const Rect work{int(v[0]),int(v[1]),int(v[2]),int(v[3])};
        for (auto& monitor:result) {
            const auto usable=intersection(monitor.work,work);
            if (usable.w && usable.h) monitor.work=usable;
        }
    }
    return result;
}
void X11Placement::positionFloat(::Window w,X11FrameState& state,Point p,int dpi,bool mapped) const {
    const auto screens=monitors();
    for (const auto& screen:screens) if (screen.work.contains(p)) {
        const auto work=screen.work;
        const auto current=geometry(w);
        if (current) {
            Rect r{0,0,std::min(current->w,work.w),std::min(current->h,work.h)};
            r.x=std::clamp(p.x-work.x-24*dpi/96,0,work.w-r.w);
            r.y=std::clamp(p.y-work.y-12*dpi/96,0,work.h-r.h);
            position(w,state,{screen.name,dpi,work.w,work.h,r,false},dpi,mapped);
        }
        break;
    }
}
std::optional<Rect> X11Placement::geometry(::Window w) const {
    XWindowAttributes a{};
    int x,y;
    ::Window child{};
    if (!XGetWindowAttributes(display_,w,&a) ||
        !XTranslateCoordinates(display_,w,a.root,0,0,&x,&y,&child)) return {};
    return Rect{x,y,a.width,a.height};
}
bool X11Placement::maximized(::Window w) const {
    const auto states=property(display_,w,state_,XA_ATOM);
    return std::find(states.begin(),states.end(),horizontal_)!=states.end() &&
           std::find(states.begin(),states.end(),vertical_)!=states.end();
}
void X11Placement::rememberNormal(::Window w,X11FrameState& state) const {
    if (!state.hidden && !maximized(w))
        if (auto rect=geometry(w)) state.normal=*rect;
}
std::optional<WindowFrame> X11Placement::capture(::Window w,const X11FrameState& state,int dpi) const {
    if (state.hidden) return state.hidden;
    const bool zoomed=maximized(w);
    auto normal=zoomed && state.normal.w ? std::optional<Rect>(state.normal) : geometry(w);
    if (!normal) return {};
    auto screens=monitors();
    auto overlap=[&](const Monitor& m) {auto r=intersection(m.work,*normal); return int64_t(r.w)*r.h;};
    const auto& screen=*std::max_element(screens.begin(),screens.end(),[&](const Monitor& a,const Monitor& b){
        return overlap(a)<overlap(b);
    });
    normal->x-=screen.work.x; normal->y-=screen.work.y;
    return WindowFrame{screen.name,dpi,screen.work.w,screen.work.h,*normal,zoomed};
}
bool X11Placement::position(::Window w,X11FrameState& state,const WindowFrame& frame,int dpi,bool mapped) const {
    const auto screens=monitors();
    auto it=std::find_if(screens.begin(),screens.end(),[&](const Monitor& m){return m.name==frame.monitor;});
    const auto& screen=it==screens.end() ? screens.front() : *it;
    const auto r=restoredBounds(frame,screen.name,dpi,screen.work.w,screen.work.h);
    const Rect client{screen.work.x+r.x,screen.work.y+r.y,r.w,r.h};
    XSizeHints hints{};
    hints.flags=USPosition|USSize|PWinGravity; hints.win_gravity=StaticGravity;
    hints.x=client.x; hints.y=client.y; hints.width=r.w; hints.height=r.h;
    XSetWMNormalHints(display_,w,&hints);
    if (mapped && maximized(w)!=frame.maximized) {
        XEvent e{};
        e.xclient.type=ClientMessage; e.xclient.window=w; e.xclient.message_type=state_; e.xclient.format=32;
        e.xclient.data.l[0]=frame.maximized ? 1 : 0;
        e.xclient.data.l[1]=horizontal_; e.xclient.data.l[2]=vertical_; e.xclient.data.l[3]=1;
        XSendEvent(display_,DefaultRootWindow(display_),False,SubstructureRedirectMask|SubstructureNotifyMask,&e);
    } else if (!mapped) {
        auto states=property(display_,w,state_,XA_ATOM);
        states.erase(std::remove_if(states.begin(),states.end(),[&](Atom a){return a==horizontal_ || a==vertical_;}),states.end());
        if (frame.maximized) {states.push_back(horizontal_);states.push_back(vertical_);}
        XChangeProperty(display_,w,state_,XA_ATOM,32,PropModeReplace,
                        reinterpret_cast<const unsigned char*>(states.data()),static_cast<int>(states.size()));
    }
    XMoveResizeWindow(display_,w,client.x,client.y,r.w,r.h);
    state.normal=client;
    if (!mapped) state.hidden=WindowFrame{screen.name,dpi,screen.work.w,screen.work.h,r,frame.maximized};
    return true;
}
}
