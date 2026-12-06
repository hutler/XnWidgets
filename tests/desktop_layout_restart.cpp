#include "xn/dock.hpp"
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#ifdef __APPLE__
#import <AppKit/AppKit.h>
#else
#include <X11/Xlib.h>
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
        if (ticks==3 && phase=="create") {
            expect(w.dockPanel(2,1,Placement::right) && w.floatPanel(4) && w.floatPanel(5),"split and float");
            expect(w.setPanelVisible(3,false) && w.setPanelVisible(3,true),"activate tab 3");
        }
        if (ticks==8 && phase=="create") {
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
