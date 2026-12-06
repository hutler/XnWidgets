#include "xn/dock.hpp"
#include <cstdio>
#include <cmath>
#ifdef _WIN32
#include "win32_demo.hpp"
#elif defined(__APPLE__)
#import <AppKit/AppKit.h>
#else
#include <X11/Xlib.h>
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
    return ok && !result && created==1 && destroyed==1 && ticks==9;
}
}
int main() {
#ifdef _WIN32
    return win32test::onDesktop([](std::wstring&){ win32test::require(check(),"native viewport contract"); });
#elif defined(__APPLE__)
    @autoreleasepool { return check() ? 0 : 1; }
#else
    return check() ? 0 : 1;
#endif
}
