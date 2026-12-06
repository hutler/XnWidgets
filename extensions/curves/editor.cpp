#include "xn/extensions/curves.hpp"
#include <cwchar>

namespace xn::curves {
namespace {
constexpr int margin=18, header=28, footer=28;
constexpr const wchar_t* names[]={L"Linear",L"Ease in",L"Ease out",L"Ease in-out"};
struct Plot {
    int w,h;
    bool usable() const {return w>2*margin+12 && h>header+footer+12;}
    int x(double v) const {return margin+int(std::lround(v*(w-2*margin)));}
    int y(double v) const {return header+int(std::lround((1.5-v)*0.5*(h-header-footer)));}
};
bool equal(Point a,Point b) {return a.x==b.x && a.y==b.y;}
}
bool Cubic::setHandle(int index,Point p) {
    if (index<0 || index>1 || !std::isfinite(p.x) || !std::isfinite(p.y) ||
        p.x<0 || p.x>1 || p.y<-.5 || p.y>1.5) return false;
    handles_[index]=p; return true;
}
Point Cubic::point(double t) const {
    t=std::clamp(t,0.,1.);
    const double u=1-t, a=3*u*u*t, b=3*u*t*t, c=t*t*t;
    return {a*handles_[0].x+b*handles_[1].x+c,a*handles_[0].y+b*handles_[1].y+c};
}
double Cubic::valueAt(double x) const {
    if (x<=0) return 0;
    if (x>=1) return 1;
    if (!std::isfinite(x)) return x;
    double low=0, high=1;
    for (int i=0;i<48;++i) {
        const double mid=(low+high)*.5;
        if (point(mid).x<x) low=mid; else high=mid;
    }
    return point((low+high)*.5).y;
}
Cubic Cubic::preset(Preset preset) {
    Cubic c;
    switch (preset) {
    case Preset::linear: c.handles_={{{1./3,1./3},{2./3,2./3}}}; break;
    case Preset::easeIn: c.handles_[1]={1,1}; break;
    case Preset::easeOut: c.handles_[0]={0,0}; break;
    case Preset::easeInOut: break;
    }
    return c;
}
void Editor::setValue(Cubic next) {dragging_=false; value_=next;}
void Editor::commit(Cubic next) {
    const Cubic old=value_;
    setValue(next);
    if (onEdit && (!equal(old.handles()[0],next.handles()[0]) || !equal(old.handles()[1],next.handles()[1])))
        onEdit(old,next);
}
void Editor::paint(dock::Canvas& c,int w,int h,const ui::Palette& p) {
    const Plot plot{w,h};
    c.fill(0,0,w,h,p.surface);
    if (!plot.usable()) return;
    const Cubic& curve=dragging_ ? preview_ : value_;
    const auto selected=curve.handles()[selected_];
    wchar_t coords[64]{};
    std::swprintf(coords,64,L"P%d   x %.3f    y %.3f",selected_+1,selected.x,selected.y);
    c.text(margin,0,w-2*margin,header,coords,p.text);
    for (int i=0;i<=4;++i) {
        const auto x=plot.x(i*.25),y=plot.y(i*.5-.5);
        c.line(x,plot.y(-.5),x,plot.y(1.5),p.border);
        c.line(plot.x(0),y,plot.x(1),y,p.border);
    }
    for (int i=0;i<2;++i) {
        const auto handle=curve.handles()[i];
        c.line(plot.x(i),plot.y(i),plot.x(handle.x),plot.y(handle.y),p.muted);
    }
    auto prev=curve.point(0);
    for (int i=1;i<=96;++i) {
        const auto next=curve.point(i/96.);
        c.line(plot.x(prev.x),plot.y(prev.y),plot.x(next.x),plot.y(next.y),p.accent);
        prev=next;
    }
    for (int i=0;i<2;++i) {
        const auto hp=curve.handles()[i]; const int x=plot.x(hp.x),y=plot.y(hp.y);
        c.fill(x-5,y-5,11,11,i==selected_ ? p.accent : p.muted);
        c.fill(x-2,y-2,5,5,p.surface);
    }
    for (int i=0;i<4;++i) {
        const int x=i*w/4,width=(i+1)*w/4-x;
        c.fill(x+1,h-footer+2,width-2,footer-3,p.raised);
        c.text(x+4,h-footer,width-8,footer,names[i],p.text);
    }
}
bool Editor::input(const dock::SurfaceInput& e) {
    using namespace dock;
    if (e.kind==InputKind::cancel || (e.kind==InputKind::key && e.key==Key::escape)) {
        const bool active=dragging_; dragging_=false; return active;
    }
    const Plot plot{e.width,e.height};
    if (!plot.usable()) {dragging_=false;return false;}
    if (dragging_) {
        if (e.kind==InputKind::move || (e.kind==InputKind::up && e.button==MouseButton::primary)) {
            const auto start=value_.handles()[selected_];
            preview_.setHandle(selected_,{std::clamp(start.x+double(e.x-downX_)/(e.width-2*margin),0.,1.),
                std::clamp(start.y-2.*(e.y-downY_)/(e.height-header-footer),-.5,1.5)});
            if (e.kind==InputKind::up) commit(preview_);
        }
        return true;
    }
    if (e.kind==InputKind::key && !e.ctrl) {
        if (e.key==Key::tab) {selected_=1-selected_; return true;}
        auto p=value_.handles()[selected_];
        const double step=e.shift ? .1 : .01;
        switch (e.key) {
        case Key::left: p.x-=step; break; case Key::right: p.x+=step; break;
        case Key::up: p.y+=step; break; case Key::down: p.y-=step; break;
        default: return false;
        }
        Cubic next=value_; next.setHandle(selected_,{std::clamp(p.x,0.,1.),std::clamp(p.y,-.5,1.5)});
        commit(next); return true;
    }
    if ((e.kind!=InputKind::down && e.kind!=InputKind::doubleClick) || e.button!=MouseButton::primary) return false;
    double distance=10;
    int nearest=-1;
    for (int i=0;i<2;++i) {
        auto hp=value_.handles()[i];
        const auto d=std::hypot(e.x-plot.x(hp.x),e.y-plot.y(hp.y));
        if (d<distance) {nearest=i;distance=d;}
    }
    if (nearest>=0) {
        downX_=e.x; downY_=e.y; selected_=nearest; preview_=value_; dragging_=true; return true;
    }
    if (e.x>=0 && e.x<e.width && e.y>=e.height-footer && e.y<e.height) {
        commit(Cubic::preset(static_cast<Preset>(std::min(3,4*e.x/e.width)))); return true;
    }
    return false;
}
dock::Surface Editor::surface() {
    return {[this](dock::Canvas& c,int w,int h,const ui::Palette& p){ paint(c,w,h,p); },{},
            [this](const dock::SurfaceInput& e){return input(e);},{}};
}
}
