#include "xn/dock.hpp"
#include "xn/extensions/gizmo.hpp"
#include "xn/history.hpp"
#include <cmath>

namespace {
using namespace xn;
using namespace xn::gizmo;
Vec3 add(Vec3 a,Vec3 b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
Vec3 mul(Vec3 a,double n) {return {a.x*n,a.y*n,a.z*n};}
double dot(Vec3 a,Vec3 b) {return a.x*b.x+a.y*b.y+a.z*b.z;}

// This camera belongs to the example. Pixels here are panel-local logical units.
struct Pixel { int x,y; };
struct Camera {
    int w,h;
    Vec3 back{.48,.6,.64}, right{.8,0,-.6}, up{-.36,.8,-.48};
    double focal() const { return std::max(1.,std::min(w,h-44)*1.25); }
    double depth(Vec3 p) const {return 8-dot(p,back);}
    std::optional<Pixel> project(Vec3 p) const {
        const double z=depth(p);
        if (z<.05) return {};
        const double x=w*.5+dot(p,right)*focal()/z, y=(h+30)*.5-dot(p,up)*focal()/z;
        if (!std::isfinite(x) || !std::isfinite(y) || std::abs(x)>1e6 || std::abs(y)>1e6) return {};
        return Pixel{int(std::lround(x)),int(std::lround(y))};
    }
    Ray ray(int x,int y) const {
        return {mul(back,8),add(mul(back,-1),add(mul(right,(x-w*.5)/focal()),mul(up,((h+30)*.5-y)/focal())))};
    }
};

struct Box {
    Frame pose;
    std::array<Vec3,8> vertices;
    Box() {
        for (int i=0;i<8;++i) vertices[i]={i&1 ? .8 : -.8,i&2 ? .6 : -.6,i&4 ? .5 : -.5};
    }
    Box transformed(const Delta& d) const {
        Box next=*this;
        for (auto& vertex:next.vertices) vertex=d.applyToPoint(vertex);
        next.pose.pivot=d.applyToPoint(pose.pivot);
        if (d.operation==Operation::rotate) for (auto& axis:next.pose.axes)
            axis=d.applyToVector(axis);
        return next;
    }
};

class Scene {
public:
    History history;
    dock::Surface surface() {
        return {[this](dock::Canvas& c,int w,int h,const ui::Palette& p){ paint(c,w,h,p); },{},
                [this](const dock::SurfaceInput& e){return input(e);},{}};
    }
    void cancel() { tool_.cancel(); preview_.reset(); hover_=Axis::none; }
private:
    Box box_;
    Manipulator tool_;
    Operation operation_=Operation::translate;
    Axis hover_=Axis::none;
    bool local_=false, snap_=false;
    std::optional<Delta> preview_;
    std::vector<Line> lines_;
    Frame frame(const Box& box,const Camera& camera) const {
        Frame f=box.pose;
        if (!local_) f.axes=Frame{}.axes;
        f.size=90*camera.depth(f.pivot)/camera.focal();
        return f;
    }
    void button(int index) {
        cancel();
        switch (index) {
        case 0: operation_=Operation::translate; break;
        case 1: operation_=Operation::rotate; break;
        case 2: operation_=Operation::scale; break;
        case 3: local_=!local_; break;
        case 4: snap_=!snap_; break;
        }
    }
    double snapStep() const {
        if (!snap_) return 0;
        if (operation_==Operation::rotate) return std::acos(-1.)/12;
        return operation_==Operation::translate ? .25 : .1;
    }
    void paint(dock::Canvas& c,int w,int h,const ui::Palette& p) {
        c.fill(0,0,w,h,p.surface);
        Camera camera{w,h};
        auto line=[&](Vec3 a,Vec3 b,ui::Color color){
            const auto from=camera.project(a), to=camera.project(b);
            if (from && to) c.line(from->x,from->y,to->x,to->y,color);
        };
        for (int i=-4;i<=4;++i) {
            double n=i;
            line({n,-.65,-4},{n,-.65,4},p.raised);
            line({-4,-.65,n},{4,-.65,n},p.raised);
        }
        const Box box=preview_ ? box_.transformed(*preview_) : box_;
        for (int i=0;i<8;++i) for (int bit:{1,2,4})
            if (!(i&bit)) line(box.vertices[i],box.vertices[i|bit],p.muted);
        const auto f=frame(box,camera);
        buildLines(operation_,f,lines_);
        const ui::Color colors[]={0xee6560,0x55b77a,0x648fe6};
        const auto hot=tool_.activeAxis()==Axis::none ? hover_ : tool_.activeAxis();
        for (const auto& segment:lines_) {
            auto color=segment.axis==hot ? p.text : colors[static_cast<int>(segment.axis)];
            line(segment.from,segment.to,color);
        }
        if (f.size>0) for (int i=0;i<3 && operation_!=Operation::rotate;++i) {
            if (auto pos=camera.project(add(f.pivot,mul(f.axes[i],1.13*f.size))))
                c.text(pos->x-3,pos->y-9,20,18,std::wstring(1,L"XYZ"[i]),colors[i]);
        }
        const wchar_t* labels[]={L"Move  W",L"Rotate  E",L"Scale  R",local_ ? L"Local  L" : L"World  L",L"Snap  S"};
        const int width=std::min(94,w/5);
        c.fill(0,0,w,32,p.surface);
        for (int i=0;i<5 && width>2;++i) {
            const bool active=i==static_cast<int>(operation_) || (i==3 && local_) || (i==4 && snap_);
            c.fill(i*width,2,width-2,28,active ? p.selection : p.raised);
            c.text(i*width+5,2,width-7,28,labels[i],active ? p.onSelection : p.text);
        }
    }
    bool input(const dock::SurfaceInput& e) {
        using namespace dock;
        if (e.kind==InputKind::cancel || (e.kind==InputKind::key && e.key==Key::escape)) {cancel();return true;}
        if (e.kind==InputKind::key && !e.ctrl) {
            switch (e.key) {
            case Key::w: button(0);break; case Key::e: button(1);break; case Key::r: button(2);break;
            case Key::l: button(3);break; case Key::s: button(4);break;
            default: return false;
            }
            return true;
        }
        Camera camera{e.width,e.height};
        const auto ray=camera.ray(e.x,e.y);
        if (e.kind==InputKind::down && e.button==MouseButton::primary) {
            int width=std::min(94,e.width/5);
            if (width>0 && e.y>=0 && e.y<32 && e.x>=0 && e.x<width*5) {button(e.x/width);return true;}
            return tool_.begin(operation_,frame(box_,camera),ray,snapStep());
        }
        if (tool_.activeAxis()==Axis::none) {
            if (e.kind!=InputKind::move) return false;
            const auto axis=hitTest(operation_,frame(box_,camera),ray);
            if (axis==hover_) return false;
            hover_=axis; return true;
        }
        if (e.kind==InputKind::move) {
            if (auto d=tool_.update(ray)) preview_=d;
            return true;
        }
        if (e.kind!=InputKind::up || e.button!=MouseButton::primary) return false;
        tool_.update(ray);
        if (auto edit=tool_.finish()) {
            Box before=box_, after=box_.transformed(*edit);
            box_=after;
            history.record([this,before]{box_=before;return true;},[this,after]{box_=after;return true;});
        }
        preview_.reset(); return true;
    }
};
}

#ifdef XN_SHOWCASE
#include "showcase/shared.hpp"
xn::dock::Surface demo::gizmoPreview() {
    auto scene=std::make_shared<Scene>();
    auto surface=scene->surface();
    surface.onInput=[scene,input=std::move(surface.onInput)](const xn::dock::SurfaceInput& e) {
        using namespace xn::dock;
        if (e.kind==InputKind::key && e.ctrl && (e.key==Key::z || e.key==Key::y)) {
            scene->cancel();
            if (e.key==Key::z) scene->history.undo(); else scene->history.redo();
            return true;
        }
        return input(e);
    };
    return surface;
}
#else
int runExample() {
    Scene scene;
    xn::dock::Workspace workspace(L"3D Manipulator");
    if (!workspace.addPanel({1,L"Viewport",scene.surface()}) ||
        !workspace.setCommands({{{L'Z'},[&]{scene.cancel();scene.history.undo();workspace.repaint();}},
                                {{L'Y'},[&]{scene.cancel();scene.history.redo();workspace.repaint();}}})) return 1;
    return workspace.run();
}
#ifndef _WIN32
int main() {return runExample();}
#endif
#endif
