#include "xn/extensions/status_bar.hpp"
#include <numeric>
#include <set>
#include <stdexcept>

namespace xn {
StatusBar::StatusBar(std::vector<Part> parts):parts_(std::move(parts)) {
    std::set<int> ids;
    for (auto& p:parts_) if (p.id<=0 || p.width<1 || !ids.insert(p.id).second)
        throw std::invalid_argument("Invalid status part");
}
const StatusBar::Part& StatusBar::part(int id) const {
    return *std::find_if(parts_.begin(),parts_.end(),[&](const auto& p){return p.id==id;});
}
bool StatusBar::update(int id,std::wstring text,int progress) {
    for (auto& p:parts_) if (p.id==id) {
        p.text=std::move(text); p.progress=std::clamp(progress,-1,100); return true;
    }
    return false;
}
std::vector<StatusBar::Slot> StatusBar::layout(int width) const {
    std::vector<size_t> order(parts_.size());
    std::iota(order.begin(),order.end(),0);
    std::stable_sort(order.begin(),order.end(),[&](auto a,auto b){return parts_[a].priority>parts_[b].priority;});
    std::vector<int> sizes(parts_.size());
    int left=std::max(0,width);
    for (auto i:order) if (i==order.front() || parts_[i].width<=left) {
        sizes[i]=std::min(left,parts_[i].width);
        left-=sizes[i];
    }
    if (!order.empty()) sizes[order.front()]+=left;
    std::vector<Slot> out;
    int x=0;
    for (size_t i=0;i<parts_.size();++i) if (sizes[i]) {
        out.push_back({parts_[i].id,x,sizes[i]}); x+=sizes[i];
    }
    return out;
}
void StatusBar::paint(dock::Canvas& c,int width,int h,const ui::Palette& p) const {
    c.fill(0,0,width,h,p.background);
    for (auto s:layout(width)) {
        const auto& item=part(s.id);
        int x=s.x+7;
        if (item.action) c.fill(s.x,0,std::max(0,s.width-1),h,s.id==focus_ ? p.selection : p.raised);
        if (item.indicator && s.width>24) {c.fill(x,h/2-3,7,7,*item.indicator); x+=13;}
        c.text(x,0,std::max(0,s.x+s.width-x-5),h,item.text,item.action ? p.accent : p.text);
        if (item.progress>=0) c.fill(s.x,h-3,int(s.width*(std::min(100,item.progress)/100.)),3,p.accent);
    }
}
bool StatusBar::input(const dock::SurfaceInput& e) {
    using namespace dock;
    std::vector<int> commands;
    for (auto s:layout(e.width)) if (part(s.id).action) {
        if (e.kind==InputKind::down && e.button==MouseButton::primary && e.x>=s.x && e.x<s.x+s.width) {
            focus_=s.id; auto invoke=part(focus_).action; invoke(); return true;
        }
        commands.push_back(s.id);
    }
    if (e.kind!=InputKind::key || commands.empty()) return false;
    auto it=std::find(commands.begin(),commands.end(),focus_);
    int n=int(commands.size()),i=it==commands.end() ? 0 : int(it-commands.begin());
    if (e.key==Key::enter || e.key==Key::space) {
        focus_=commands[i]; auto invoke=part(focus_).action; invoke(); return true;
    }
    if (e.key!=Key::left && e.key!=Key::right) return false;
    if (it!=commands.end()) i=(i+n+(e.key==Key::left ? -1 : 1))%n;
    focus_=commands[i];
    return true;
}
} // namespace xn
