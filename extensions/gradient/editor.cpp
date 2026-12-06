#include "xn/extensions/gradient.hpp"
#include <cwchar>

namespace xn::gradient {
namespace {
constexpr int margin=18, rampY=14, rampH=38, markerY=64, channelsY=86, channelH=24;
bool valid(Color c) { return c.rgb<=0xffffff && std::isfinite(c.alpha) && c.alpha>=0 && c.alpha<=1; }
int byte(ui::Color c,int channel) {return int(c>>(16-channel*8)&255);}
ui::Color mix(ui::Color a,ui::Color b,double t) {
    ui::Color result=0;
    for (int i=0;i<3;++i) result=(result<<8)|static_cast<unsigned>(std::lround(byte(a,i)+(byte(b,i)-byte(a,i))*t));
    return result;
}
auto findStop(const Ramp& r,unsigned id) {
    return std::find_if(r.stops().begin(),r.stops().end(),[&](const Stop& s){return s.id==id;});
}
bool interior(double p){return p>0 && p<1;}
void sortStops(std::vector<Stop>& stops) {
    std::sort(stops.begin(),stops.end(),[](const Stop& a,const Stop& b){return a.position<b.position;});
}
}
unsigned Ramp::add(double p,Color c) {
    if (!interior(p) || !valid(c) || !next_ ||
        std::any_of(stops_.begin(),stops_.end(),[&](const Stop& s){return s.position==p;})) return 0;
    unsigned id=next_++; stops_.push_back({id,p,c}); sortStops(stops_); return id;
}
bool Ramp::move(unsigned id,double p) {
    if (id<=2 || !interior(p)) return false;
    auto it=findStop(*this,id);
    if (it==stops_.end() || std::any_of(stops_.begin(),stops_.end(),[&](const Stop& s){return s.id!=id && s.position==p;}))
        return false;
    stops_[it-stops_.cbegin()].position=p; sortStops(stops_); return true;
}
bool Ramp::setColor(unsigned id,Color c) {
    auto it=findStop(*this,id);
    if (it==stops_.end() || !valid(c)) return false;
    stops_[it-stops_.cbegin()].color=c; return true;
}
bool Ramp::erase(unsigned id) {
    auto it=findStop(*this,id);
    if (id<=2 || it==stops_.end()) return false;
    stops_.erase(it); return true;
}
Color Ramp::sample(double p) const {
    if (!(p>0)) return stops_.front().color;
    if (p>=1) return stops_.back().color;
    auto b=std::upper_bound(stops_.begin(),stops_.end(),p,[](double v,const Stop& s){return v<s.position;});
    const auto& a=*(b-1);
    const double t=(p-a.position)/(b->position-a.position);
    return {mix(a.color.rgb,b->color.rgb,t),a.color.alpha+(b->color.alpha-a.color.alpha)*t};
}
void Editor::setValue(Ramp r) {
    value_=std::move(r); drag_=-1;
    if (findStop(value_,selected_)==value_.stops().end()) selected_=1;
}
void Editor::commit(Ramp r) {
    auto before=value_; setValue(std::move(r));
    if (onEdit) onEdit(before,value_);
}
void Editor::paint(dock::Canvas& c,int w,int h,const ui::Palette& p) {
    c.fill(0,0,w,h,p.surface);
    const int width=w-2*margin;
    if (width<2) return;
    const auto& ramp=drag_>=0 ? preview_ : value_;
    for (int x=0;x<width;++x) {
        const auto color=ramp.sample(double(x)/(width-1));
        for (int y=0;y<rampH;y+=10) {
            const auto back=((x/10+y/10)%2) ? p.surface : p.border;
            c.fill(margin+x,rampY+y,1,std::min(10,rampH-y),mix(back,color.rgb,color.alpha));
        }
    }
    for (const auto& s:ramp.stops()) {
        const int x=margin+int(std::lround((width-1)*s.position));
        c.fill(x-5,markerY-9,11,16,s.id==selected_ ? p.accent : p.border);
        c.fill(x-3,markerY-6,7,10,s.color.rgb);
    }
    const auto& stop=*findStop(ramp,selected_);
    for (int i=0;i<4 && channelsY+(i+1)*channelH<=h;++i) {
        const double amount=i==3 ? stop.color.alpha : byte(stop.color.rgb,i)/255.;
        const int y=channelsY+i*channelH;
        wchar_t label[16]; std::swprintf(label,16,L"%lc %d",L"RGBA"[i],int(std::lround(amount*255)));
        c.text(margin,y,58,channelH,label,p.text);
        const int x=margin+62,span=w-margin-x;
        if (span>1) {
            c.fill(x,y+9,span,6,p.raised);
            c.fill(x,y+9,std::max(1,int(amount*span)),6,p.accent);
        }
    }
}
bool Editor::input(const dock::SurfaceInput& e) {
    using namespace dock;
    if (e.kind==InputKind::cancel || (e.kind==InputKind::key && e.key==Key::escape)) {
        const bool active=drag_>=0; drag_=-1; return active;
    }
    const int width=e.width-2*margin;
    if (width<2) {drag_=-1;return false;}
    const double pos=std::clamp(double(e.x-margin)/(width-1),0.,1.);
    if (drag_<0 && e.kind==InputKind::key && (e.key==Key::erase || e.key==Key::backspace)) {
        Ramp next=value_; if (!next.erase(selected_)) return false;
        selected_=1; commit(std::move(next));return true;
    }
    if (drag_<0 && (e.kind==InputKind::down || e.kind==InputKind::doubleClick) && e.button==MouseButton::primary) {
        if (e.kind==InputKind::doubleClick && e.y>=rampY && e.y<rampY+rampH) {
            Ramp next=value_; auto id=next.add(pos,next.sample(pos));
            if (id) {selected_=id;commit(std::move(next));} return true;
        }
        if (e.y>=rampY+rampH && e.y<=markerY+9) {
            const auto it=std::min_element(value_.stops().begin(),value_.stops().end(),[&](const Stop& a,const Stop& b){
                return std::abs(a.position-pos)<std::abs(b.position-pos);
            });
            if (std::abs(it->position-pos)*(width-1)>10) return false;
            selected_=it->id;
            if (selected_<=2) return true;
            drag_=0; start_=it->position;
        } else if (e.y>=channelsY && e.y<channelsY+4*channelH && e.x>=margin+62 && e.x<e.width-margin && width>63) {
            drag_=1+(e.y-channelsY)/channelH;
        } else return false;
        downX_=e.x; preview_=value_; changed_=false;
    }
    if (drag_<0) return false;
    if (e.kind==InputKind::move || e.kind==InputKind::down || (e.kind==InputKind::up && e.button==MouseButton::primary)) {
        const int channel=drag_-1;
        const auto original=*findStop(value_,selected_);
        if (drag_==0) {
            const double at=std::clamp(start_+double(e.x-downX_)/(width-1),0.,1.);
            if (preview_.move(selected_,at)) changed_=at!=start_;
        } else if (width>63) {
            const double amount=std::clamp(double(e.x-margin-62)/(width-63),0.,1.);
            const int v=int(std::lround(amount*255)); auto color=original.color;
            if (channel==3) color.alpha=v/255.;
            else {
                const int shift=16-channel*8;
                color.rgb=(color.rgb&~(255u<<shift))|(static_cast<unsigned>(v)<<shift);
            }
            preview_.setColor(selected_,color);
            changed_=color.rgb!=original.color.rgb || color.alpha!=original.color.alpha;
        }
        if (e.kind==InputKind::up) {
            if (changed_) commit(preview_); else drag_=-1;
        }
    }
    return true;
}
dock::Surface Editor::surface() {
    return {[this](dock::Canvas& c,int w,int h,const ui::Palette& p){paint(c,w,h,p);},{},
            [this](const dock::SurfaceInput& e){return input(e);},{}};
}
}
