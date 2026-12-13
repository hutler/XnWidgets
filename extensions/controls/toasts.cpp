#include "xn/extensions/toasts.hpp"
namespace xn {
void Toasts::show(Notice notice,Clock::time_point now) {
    if (notice.message.empty() || notice.duration.count()<=0) return;
    if (entries_.size()==3) entries_.pop_back();
    auto until=now+notice.duration;
    entries_.push_front({std::move(notice),until});
}
bool Toasts::tick(bool visible,Clock::time_point now) {
    auto before=size();
    if (!visible) clear();
    else entries_.erase(std::remove_if(entries_.begin(),entries_.end(),
        [&](const auto& n){return n.expires<=now;}),entries_.end());
    return size()!=before;
}
void Toasts::paint(dock::Canvas& c,int w,int h,const ui::Palette& p) const {
    int x=std::max(0,w-380), action=std::max(x,w-114);
    int y=h-48;
    for (const auto& item:entries_) {
        if (y<0) break;
        const auto& n=item.notice;
        c.fill(x,y,w-x,42,p.raised);
        c.fill(x,y,3,42,p.accent);
        c.text(x+10,y,std::max(0,(n.invoke ? action : w-30)-x-14),42,n.message,p.text);
        if (n.invoke) c.text(action,y,82,42,n.action,p.accent);
        c.text(w-26,y,22,42,L"\u00d7",p.muted);
        y-=48;
    }
}
bool Toasts::input(const dock::SurfaceInput& e) {
    using namespace dock;
    if (entries_.empty()) return false;
    size_t index=0;
    bool invoke=false;
    if (e.kind==InputKind::key) {
        if (e.key!=Key::escape && e.key!=Key::enter) return false;
        invoke=e.key==Key::enter;
    } else if (e.kind==InputKind::down && e.button==MouseButton::primary) {
        if (e.x<std::max(0,e.width-380) || e.y<0 || e.y>=e.height) return false;
        int offset=e.height-1-e.y;
        index=size_t(offset/48);
        if (index>=size() || offset%48<6 || e.height<int(index+1)*48) return false;
        if (e.x<e.width-30) {
            if (e.x<e.width-114 || !entries_[index].notice.invoke) return true;
            invoke=true;
        }
    } else return false;
    auto action=std::move(entries_[index].notice.invoke);
    entries_.erase(entries_.begin()+index);
    if (invoke && action) action();
    return true;
}
} // namespace xn
