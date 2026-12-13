#include "xn/extensions/breadcrumbs.hpp"
#include <set>

namespace xn {
bool Breadcrumbs::setPath(std::vector<Part> path) {
    std::set<int> ids;
    for (const auto& p:path) if (p.id<=0 || p.name.empty() || !ids.insert(p.id).second) return false;
    path_=std::move(path);
    menu_=false;
    focus_=path_.empty() ? 0 : path_.back().id;
    return true;
}
std::vector<Breadcrumbs::Slot> Breadcrumbs::layout(int width) const {
    if (path_.empty() || width<=0) return {};
    auto size=[&](size_t i){return int(std::min<size_t>(16,path_[i].name.size()))*9+28;};
    size_t i=path_.size();
    int room=width;
    while (i && size(i-1)+(i>1 ? 42 : 0)<=room) { room-=size(i-1); --i; }
    if (i==path_.size() && (i==1 || width>78)) --i;
    std::vector<Slot> slots;
    int x=0;
    if (i) {
        x=std::min(width,42);
        slots.push_back({0,0,x});
    }
    for (;i<path_.size();++i) {
        int w=std::min(width-x,size(i));
        slots.push_back({path_[i].id,x,w});
        x+=w;
    }
    return slots;
}
void Breadcrumbs::activate(int id) {
    menu_=false;
    focus_=id;
    if (navigate) navigate(id);
}
void Breadcrumbs::paint(dock::Canvas& c,int width,int height,const ui::Palette& p) const {
    const auto slots=layout(width);
    for (auto s:slots) {
        auto i=std::find_if(path_.begin(),path_.end(),[&](const auto& item){return item.id==s.id;});
        const bool active=s.id==focus_;
        c.fill(s.x,0,s.width-1,30,active ? p.selection : p.raised);
        c.text(s.x+8,0,std::max(0,s.width-12),30,i==path_.end() ? L"..." : i->name+L"  /",
               active ? p.onSelection : p.text);
    }
    if (!menu_ || slots.empty() || slots.front().id) return;
    int end=int(path_.size())-int(slots.size())+1;
    for (int i=first_;i<end && 30+(i-first_)*28<height;++i) {
        int y=30+(i-first_)*28;
        c.fill(0,y,std::min(width,220),28,i==highlight_ ? p.selection : p.raised);
        c.text(8,y,std::min(width,220)-12,28,path_[i].name,i==highlight_ ? p.onSelection : p.text);
    }
}
bool Breadcrumbs::input(const dock::SurfaceInput& e) {
    using namespace dock;
    auto slots=layout(e.width);
    if (slots.empty()) return false;
    const int hidden=slots.front().id ? 0 : int(path_.size())-int(slots.size())+1;
    if (!hidden) menu_=false;
    auto reveal=[&] {
        int page=std::max(1,(e.height-30)/28);
        highlight_=std::clamp(highlight_,0,hidden-1);
        first_=std::clamp(first_,std::max(0,highlight_-page+1),highlight_);
    };
    auto open=[&](int id) {
        if (id) {activate(id);return;}
        menu_=!menu_; focus_=0; highlight_=hidden-1; first_=0; reveal();
    };
    if (e.kind==InputKind::cancel) { bool was=menu_; menu_=false; return was; }
    if (e.kind==InputKind::down && e.button==MouseButton::primary) {
        if (e.y>=0 && e.y<30) for (auto slot:slots) {
            if (e.x>=slot.x && e.x<slot.x+slot.width) {open(slot.id);return true;}
        }
        if (!menu_) return false;
        int i=first_+(e.y-30)/28;
        if (e.y>=30 && e.x>=0 && e.x<220 && i<hidden) activate(path_[i].id);
        else menu_=false;
        return true;
    }
    if (e.kind==InputKind::wheel && menu_) { highlight_+=e.wheel>0 ? -1 : 1; reveal(); return true; }
    if (e.kind!=InputKind::key) return false;
    if (menu_) {
        reveal();
        if (e.key==Key::escape) menu_=false;
        else if (e.key==Key::enter || e.key==Key::space) activate(path_[highlight_].id);
        else if (e.key==Key::up || e.key==Key::down) {highlight_+=e.key==Key::up ? -1 : 1; reveal();}
        else return false;
        return true;
    }
    auto it=std::find_if(slots.begin(),slots.end(),[&](auto s){return s.id==focus_;});
    int index=it==slots.end() ? 0 : int(it-slots.begin());
    if (e.key==Key::left || e.key==Key::right) index+=e.key==Key::left ? -1 : 1;
    else if (e.key==Key::home) index=0;
    else if (e.key==Key::end) index=int(slots.size())-1;
    else if (e.key==Key::enter || e.key==Key::space) {open(slots[index].id);return true;}
    else return false;
    focus_=slots[std::clamp(index,0,int(slots.size())-1)].id;
    return true;
}
} // namespace xn
