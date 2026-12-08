#include "workspace_layout_x11.hpp"
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#ifdef XN_HAS_XRANDR
#include <X11/extensions/Xrandr.h>
#endif
#include <algorithm>

#include "x11_geometry.hpp"

namespace xn::dock::detail {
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
}
