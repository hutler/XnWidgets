#include "xn/extensions/path_editor.hpp"
#include <utility>

namespace xn::paths {
namespace {
using namespace vg;
Point add(Point a,Point b) { return {a.x+b.x,a.y+b.y}; }
Point sub(Point a,Point b) { return {a.x-b.x,a.y-b.y}; }
bool zero(Point a) { return !a.x && !a.y; }
bool nearPoint(Point a,Point b) { return std::hypot(a.x-b.x,a.y-b.y)<=6; }
Anchor& node(Shape& shape,Node n) { return shape.path.contours[n.contour].nodes[n.index]; }
}

void Editor::setScene(vg::Scene scene,size_t index) {
    cancel();
    scene_=std::move(scene);
    active_=index<scene_.size() ? index : 0;
    selected_.clear();
}
bool Editor::setShape(size_t i,vg::Shape shape) {
    if (i>=scene_.size()) return false;
    cancel();
    scene_[i]=std::move(shape);
    if (i==active_) selected_.clear();
    return true;
}
bool Editor::select(size_t index) {
    if (index>=scene_.size()) return false;
    cancel();
    active_=index;
    selected_.clear();
    return true;
}
void Editor::setTool(Tool tool) { cancel(); tool_=tool; }
void Editor::setGrid(double s,bool snap) {
    spacing_=s>0 && std::isfinite(s) ? s : 0;
    snap_=snap;
}
void Editor::setView(double zoom,Point offset) {
    if (!std::isfinite(zoom) || !std::isfinite(offset.x) || !std::isfinite(offset.y)) return;
    cancel();
    zoom_=std::clamp(zoom,.001,1024.);
    offset_=offset;
}
Transform Editor::view() const {
    return Transform::translate(offset_.x,offset_.y)*Transform::scale(zoom_,zoom_);
}
Point Editor::snapped(Point p) const {
    if (!snap_ || spacing_<=0) return p;
    auto& t=scene_[active_].transform;
    auto world=t.apply(p);
    auto quantize=[&](double v){return std::round(v/spacing_)*spacing_;};
    auto inverse=t.inverse();
    return inverse ? inverse->apply({quantize(world.x),quantize(world.y)}) : p;
}
bool Editor::cancel() {
    if (drag_==Drag::none) return false;
    if (drag_==Drag::pan) offset_=panStart_;
    else {
        scene_[active_]=std::move(before_);
        if (drag_==Drag::pen) selected_.clear();
    }
    drag_=Drag::none;
    changed_=false;
    return true;
}
void Editor::finish() {
    drag_=Drag::none;
    auto previous=std::move(before_);
    changed_=false;
    if (onEdit) onEdit(active_,previous,scene_[active_]);
}
bool Editor::eraseSelected() {
    if (drag_!=Drag::none || selected_.empty()) return false;
    auto& s=scene_[active_];
    before_=s;
    auto& contours=s.path.contours;
    std::sort(selected_.begin(),selected_.end(),[](Node a,Node b) {
        return a.contour==b.contour ? a.index>b.index : a.contour>b.contour;
    });
    for (auto n:selected_) {
        auto& c=contours[n.contour];
        c.nodes.erase(c.nodes.begin()+n.index);
        if (c.nodes.size()<2) c.closed=false;
        if (c.nodes.empty()) contours.erase(contours.begin()+n.contour);
    }
    selected_.clear();
    finish();
    return true;
}
bool Editor::toggleClosed() {
    if (drag_!=Drag::none || scene_.empty()) return false;
    auto& s=scene_[active_];
    auto& cs=s.path.contours;
    if (cs.empty()) return false;
    auto& c=selected_.empty() ? cs.back() : cs[selected_.back().contour];
    if (c.nodes.size()<2) return false;
    before_=s;
    c.closed=!c.closed;
    finish();
    return true;
}

bool Editor::input(const dock::SurfaceInput& e) {
    using namespace dock;
    const Point mouse{double(e.x),double(e.y)};
    if (e.kind==InputKind::cancel || (e.kind==InputKind::key && e.key==Key::escape)) {
        if (cancel()) return true;
        selected_.clear();
        return true;
    }
    if (drag_==Drag::none) {
        if (e.kind==InputKind::key) {
            if (e.key==Key::erase || e.key==Key::backspace) return eraseSelected();
            if (e.key==Key::enter) return toggleClosed();
            return false;
        }
        if (e.kind==InputKind::wheel && std::isfinite(e.wheel)) {
            const auto next=std::clamp(zoom_*std::pow(1.2,e.wheel),.001,1024.);
            const double k=next/zoom_;
            setView(next,{mouse.x+(offset_.x-mouse.x)*k,mouse.y+(offset_.y-mouse.y)*k});
            return true;
        }
        if (e.kind!=InputKind::down) return false;
        if (e.button==MouseButton::middle || e.button==MouseButton::secondary) {
            drag_=Drag::pan;
            panStart_=offset_;
            down_=mouse;
            return true;
        }
    }
    if (drag_==Drag::pan) {
        if (e.kind!=InputKind::move && e.kind!=InputKind::up) return false;
        offset_=add(panStart_,sub(mouse,down_));
        if (e.kind==InputKind::up) drag_=Drag::none;
        return true;
    }
    if (scene_.empty()) return false;
    auto& s=scene_[active_];
    auto& cs=s.path.contours;
    const auto t=view()*s.transform;
    auto inverse=t.inverse();
    if (!inverse) return false;
    const auto local=inverse->apply(mouse);
    if (drag_!=Drag::none) {
        if (e.kind!=InputKind::move && e.kind!=InputKind::up) return false;
        const auto delta=sub(local,down_);
        auto& anchor=node(s,target_);
        const Anchor original=drag_==Drag::pen ? Anchor{} : node(before_,target_);
        changed_=drag_==Drag::pen || !zero(delta);
        if (drag_==Drag::nodes) {
            auto d=changed_ ? sub(snapped(add(original.position,delta)),original.position) : Point{};
            changed_=!zero(d);
            for (auto n:selected_) node(s,n).position=add(node(before_,n).position,d);
        } else if (drag_==Drag::pen) {
            anchor.out=delta;
            anchor.in={-delta.x,-delta.y};
        } else if (drag_==Drag::incoming) anchor.in=add(original.in,delta);
        else anchor.out=add(original.out,delta);
        if (e.kind==InputKind::up) {
            if (changed_) finish();
            else cancel();
        }
        return true;
    }
    if (e.button!=MouseButton::primary) return false;
    down_=local;
    auto begin=[&](Node n,Drag kind) {
        target_=n;
        drag_=kind;
        before_=s;
        return true;
    };
    if (tool_==Tool::pen) {
        if (!cs.empty() && !cs.back().closed && cs.back().nodes.size()>=2 &&
            nearPoint(t.apply(cs.back().nodes.front().position),mouse)) {
            selected_={{cs.size()-1,0}};
            return toggleClosed();
        }
        before_=s;
        s.path.lineTo(snapped(local));
        target_={cs.size()-1,cs.back().nodes.size()-1};
        selected_={target_};
        drag_=Drag::pen;
        return true;
    }
    for (auto n:selected_) {
        auto& a=node(s,n);
        if (!zero(a.in) && nearPoint(mouse,t.apply(add(a.position,a.in)))) return begin(n,Drag::incoming);
        if (!zero(a.out) && nearPoint(mouse,t.apply(add(a.position,a.out)))) return begin(n,Drag::outgoing);
    }
    for (size_t j=0;j<cs.size();++j) for (size_t i=0;i<cs[j].nodes.size();++i) {
        Node n{j,i};
        if (!nearPoint(mouse,t.apply(node(s,n).position))) continue;
        auto found=std::find(selected_.begin(),selected_.end(),n);
        if (found!=selected_.end() && (e.ctrl || e.shift)) {selected_.erase(found);return true;}
        if (found==selected_.end()) {
            if (!e.ctrl && !e.shift) selected_.clear();
            selected_.push_back(n);
        }
        return begin(n,Drag::nodes);
    }
    selected_.clear();
    for (size_t i=scene_.size();i-->0;) {
        if (hitTest(scene_[i],mouse,{view()},pixelScale_)) {
            select(i);
            if (onSelect) onSelect(i);
            break;
        }
    }
    return true;
}

void Editor::paint(dock::Canvas& canvas,int w,int h,const ui::Palette& p) {
    pixelScale_=canvas.pixelScale();
    canvas.fill(0,0,w,h,p.background);
    const double pitch=spacing_*zoom_;
    if (pitch>=8 && std::isfinite(pitch)) {
        for (double x=std::fmod(offset_.x,pitch);x<w;x+=pitch) if (x>=0)
            canvas.fill(int(x),0,1,h,p.surface);
        for (double y=std::fmod(offset_.y,pitch);y<h;y+=pitch) if (y>=0)
            canvas.fill(0,int(y),w,1,p.surface);
    }
    if (scene_.empty()) return;
    if (!vg::paint(canvas,scene_,w,h,{view(),{},p.accent})) {
        canvas.text(8,8,w-16,24,L"Cannot render this view",p.text);
        return;
    }
    auto& s=scene_[active_];
    auto t=view()*s.transform;
    auto visible=[&](Point a){return a.x>=-8 && a.y>=-8 && a.x<=w+8. && a.y<=h+8.;};
    auto marker=[&](Point a,int r,ui::Color fill){
        if (!visible(a)) return;
        int x=int(std::lround(a.x)), y=int(std::lround(a.y));
        canvas.fill(x-r-1,y-r-1,2*r+3,2*r+3,0x18202b);
        canvas.fill(x-r,y-r,2*r+1,2*r+1,fill);
    };
    for (auto n:selected_) {
        auto& a=node(s,n);
        auto origin=t.apply(a.position);
        for (auto delta:{a.in,a.out}) if (!zero(delta)) {
            auto handle=t.apply(add(a.position,delta));
            if (visible(origin) && visible(handle))
                canvas.line(int(origin.x),int(origin.y),int(handle.x),int(handle.y),p.accent);
            marker(handle,3,p.accent);
        }
    }
    for (auto& c:s.path.contours) for (auto& a:c.nodes) marker(t.apply(a.position),3,0xffffff);
    for (auto n:selected_) marker(t.apply(node(s,n).position),5,p.accent);
}
dock::Surface Editor::surface() {
    dock::Surface s;
    s.onInput=[this](auto& e){return input(e);};
    s.paint=[this](auto& canvas,int w,int h,auto& p){paint(canvas,w,h,p);};
    return s;
}
}
