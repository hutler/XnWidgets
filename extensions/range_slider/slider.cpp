#include "xn/extensions/range_slider.hpp"
#include <cwchar>

namespace xn::range {
namespace {
constexpr int margin=16, top=30, bottom=56;
Interval panned(Interval range,double delta) {
    delta=std::clamp(delta,-range.first,1-range.last);
    return {range.first+delta,range.last+delta};
}
}
bool Slider::setValue(Interval r) {
    if (!std::isfinite(r.first) || !std::isfinite(r.last) || r.first<0 || r.last>1 ||
        r.last-r.first+1e-14<minimumSpan) return false;
    value_=r; drag_=Drag::none; return true;
}
void Slider::commit(Interval r) {
    const auto old=value_;
    if (setValue(r) && (old.first!=r.first || old.last!=r.last) && onEdit) onEdit(old,r);
}
void Slider::paint(dock::Canvas& c,int w,int h,const ui::Palette& p) const {
    c.fill(0,0,w,h,p.surface);
    const int extent=w-2*margin;
    if (extent<=0 || h<bottom) return;
    const auto r=displayed();
    const int left=margin+int(std::lround(r.first*extent)),right=margin+int(std::lround(r.last*extent));
    wchar_t text[64]{};
    std::swprintf(text,64,L"%.1f%%  –  %.1f%%",100*r.first,100*r.last);
    c.text(margin,0,extent,top,text,p.text);
    c.fill(margin,top,extent,bottom-top,p.raised);
    c.fill(left,top,right-left,bottom-top,p.selection);
    c.fill(left-2,top,4,bottom-top,p.accent); c.fill(right-2,top,4,bottom-top,p.accent);
}
bool Slider::input(const dock::SurfaceInput& e) {
    using namespace dock;
    if (e.kind==InputKind::cancel || (e.kind==InputKind::key && e.key==Key::escape)) {
        const bool active=drag_!=Drag::none; drag_=Drag::none; return active;
    }
    const int extent=e.width-2*margin;
    if (extent<=0 || e.height<bottom) {drag_=Drag::none;return false;}
    if (drag_==Drag::none) {
        if (e.kind==InputKind::key && !e.ctrl && (e.key==Key::left || e.key==Key::right)) {
            commit(panned(value_,(e.key==Key::left ? -1 : 1)*(value_.last-value_.first)*.1));return true;
        }
        if (e.y<top || e.y>=bottom || e.x<margin-6 || e.x>e.width-margin+6) return false;
        if (e.kind==InputKind::doubleClick && e.button==MouseButton::primary) {commit({0,1});return true;}
        if (e.kind!=InputKind::down || e.button!=MouseButton::primary) return false;
        const double left=(e.x-margin)-value_.first*extent, right=value_.last*extent-(e.x-margin);
        if (std::min(std::abs(left),std::abs(right))<=6) drag_=std::abs(left)<=std::abs(right) ? Drag::first : Drag::last;
        else if (left>0 && right>0) drag_=Drag::pan;
        else return false;
        down_=e.x; preview_=value_; return true;
    }
    if (e.kind==InputKind::move || (e.kind==InputKind::up && e.button==MouseButton::primary)) {
        const double delta=double(e.x-down_)/extent;
        if (drag_==Drag::pan) preview_=panned(value_,delta);
        else if (drag_==Drag::first) preview_.first=std::clamp(value_.first+delta,0.,std::max(0.,value_.last-minimumSpan));
        else preview_.last=std::clamp(value_.last+delta,std::min(1.,value_.first+minimumSpan),1.);
        if (e.kind==InputKind::up) commit(preview_);
    }
    return true;
}
dock::Surface Slider::surface() {
    return {[this](dock::Canvas& c,int w,int h,const ui::Palette& p){paint(c,w,h,p);},{},
            [this](const dock::SurfaceInput& e){return input(e);},{}};
}
}
