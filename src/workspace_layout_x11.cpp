#include "x11_geometry.hpp"
#include <X11/Xatom.h>
#include <X11/Xutil.h>

namespace xn::dock::detail {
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
