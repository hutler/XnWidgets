#include "xn/keyed_tree.hpp"
#include <algorithm>
#include <climits>

namespace xn::ui {
namespace { constexpr int rowHeight=23, indent=16; }

bool KeyedTree::setLabel(const std::string& id,std::wstring label) {
    auto it=indices_.find(id);
    if (it==indices_.end()) return false;
    items_[it->second].label=std::move(label);
    return true;
}

bool KeyedTree::setItems(std::vector<KeyedTreeItem> items) {
    if (items.size()>INT_MAX) return false;
    std::map<std::string,size_t> index;
    std::set<std::string> parents;
    for (size_t i=0;i<items.size();++i) {
        const auto& item=items[i];
        if (item.id.empty() || (!item.parent.empty() && !index.count(item.parent)) ||
            !index.emplace(item.id,i).second) return false;
        if (!item.parent.empty()) parents.insert(item.parent);
    }
    const auto oldTop=top_<static_cast<int>(visible_.size()) ? items_[visible_[top_]].id : std::string{};
    for (auto it=selected_.begin();it!=selected_.end();) { if (!index.count(*it)) it=selected_.erase(it); else ++it; }
    for (auto it=expanded_.begin();it!=expanded_.end();) { if (!parents.count(*it)) it=expanded_.erase(it); else ++it; }
    for (const auto& item:items) if (item.parent.empty() && !indices_.count(item.id)) expanded_.insert(item.id);
    if (!index.count(anchor_)) anchor_.clear();
    items_=std::move(items); indices_=std::move(index); parents_=std::move(parents);
    ++revision_; cancel(); rebuild();
    if (auto row=indices_.find(oldTop);row!=indices_.end()) {
        auto pos=std::lower_bound(visible_.begin(),visible_.end(),row->second);
        if (pos!=visible_.end() && *pos==row->second) top_=int(pos-visible_.begin());
    }
    return true;
}
void KeyedTree::rebuild() {
    visible_.clear(); depths_.resize(items_.size());
    std::vector<bool> shown(items_.size());
    for (size_t i=0;i<items_.size();++i) {
        const auto& parent=items_[i].parent;
        shown[i]=parent.empty() || (shown[indices_.at(parent)] && expanded_.count(parent));
        depths_[i]=parent.empty() ? 0 : depths_[indices_.at(parent)]+1;
        if (shown[i]) visible_.push_back(i);
    }
    top_=std::clamp(top_,0,std::max(0,int(visible_.size())-1));
}
KeyedTree::Keys KeyedTree::selected() const {
    Keys keys;
    for (const auto& item:items_) if (selected_.count(item.id)) keys.push_back(item.id);
    return keys;
}
bool KeyedTree::select(const Keys& keys) {
    std::set<std::string> next;
    for (const auto& id:keys) if (!indices_.count(id) || !next.insert(id).second) return false;
    selected_=std::move(next); anchor_=keys.empty() ? std::string{} : keys.back(); cancel();
    return true;
}
bool KeyedTree::expand(const std::string& id,bool open) {
    if (!parents_.count(id)) return false;
    if (open) expanded_.insert(id); else expanded_.erase(id);
    rebuild(); return true;
}
void KeyedTree::cancel() { pressed_.clear(); target_.clear(); dragging_=false; collapseOnClick_=false; }
void KeyedTree::choose(const std::string& id,bool toggle,bool range) {
    const auto before=selected_;
    if (range && indices_.count(anchor_) &&
        std::binary_search(visible_.begin(),visible_.end(),indices_.at(anchor_))) {
        if (!toggle) selected_.clear();
        const auto limits=std::minmax(indices_.at(anchor_),indices_.at(id));
        for (auto i:visible_) if (i>=limits.first && i<=limits.second) selected_.insert(items_[i].id);
    } else {
        if (!toggle) selected_.clear();
        if (!toggle || !selected_.erase(id)) selected_.insert(id);
        anchor_=id;
    }
    if (before!=selected_ && onSelection) onSelection(selected());
}
bool KeyedTree::input(const dock::SurfaceInput& e) {
    using namespace dock;
    if (e.kind==InputKind::cancel || (e.kind==InputKind::key && e.key==Key::escape)) {cancel(); return true;}
    const int page=std::max(1,e.height/rowHeight);
    const int maximum=std::max(0,int(visible_.size())-page);
    top_=std::clamp(top_,0,maximum);
    if (e.kind==InputKind::wheel) {top_=std::clamp(top_-int(std::lround(3*e.wheel)),0,maximum);return true;}
    if (e.kind==InputKind::key && e.ctrl && e.key==Key::a) {
        Keys keys; for (auto i:visible_) keys.push_back(items_[i].id);
        select(keys); if (onSelection) onSelection(keys); return true;
    }
    const int pos=top_+std::max(0,e.y)/rowHeight;
    std::string id;
    if (e.x>=0 && e.x<e.width && e.y>=0 && e.y<e.height && pos<int(visible_.size())) id=items_[visible_[pos]].id;
    if (e.kind==InputKind::down && e.button==MouseButton::primary && !id.empty()) {
        cancel();
        if (parents_.count(id) && e.x<(depths_[indices_.at(id)]+1)*indent) return expand(id,!expanded_.count(id));
        pressed_=id; downX_=e.x; downY_=e.y;
        collapseOnClick_=!e.ctrl && !e.shift && selected_.count(id);
        if (!collapseOnClick_) choose(id,e.ctrl,e.shift);
        return true;
    }
    if (pressed_.empty()) return false;
    if (e.kind==InputKind::move) {
        if (!dragging_ && std::abs(e.x-downX_)+std::abs(e.y-downY_)>=5 && selected_.count(pressed_)) dragging_=true;
        if (dragging_) target_=id;
        return true;
    }
    if (e.kind!=InputKind::up || e.button!=MouseButton::primary) return false;
    const bool drop=dragging_, single=collapseOnClick_ && id==pressed_;
    cancel();
    if (!drop) { if (single) choose(id,false,false); return true; }
    if (id.empty() || !allowDrop || !onDrop) return true;
    for (auto p=id;!p.empty();p=items_[indices_.at(p)].parent) if (selected_.count(p)) return true;
    const auto keys=selected();
    const auto revision=revision_;
    if (!keys.empty() && allowDrop(keys,id) && revision==revision_ && keys==selected() && onDrop) onDrop(keys,id);
    return true;
}
void KeyedTree::paint(dock::Canvas& c,int w,int h,const Palette& p) {
    c.fill(0,0,w,h,p.surface);
    top_=std::clamp(top_,0,std::max(0,int(visible_.size())-std::max(1,h/rowHeight)));
    for (int pos=top_, y=0;pos<int(visible_.size()) && y<h;++pos,y+=rowHeight) {
        const auto i=visible_[pos]; const auto& item=items_[i];
        const bool selected=selected_.count(item.id)!=0;
        if (selected) c.fill(0,y,w,rowHeight,p.selection);
        if (dragging_ && target_==item.id) c.fill(0,y+rowHeight-2,w,2,p.accent);
        const int x=depths_[i]*indent;
        if (parents_.count(item.id)) c.text(x,y,indent,rowHeight,expanded_.count(item.id)?L"−":L"+",p.muted);
        c.text(x+indent,y,std::max(0,w-x-indent),rowHeight,item.label,selected?p.onSelection:p.text);
    }
}
dock::Surface KeyedTree::surface() {
    return {[this](dock::Canvas& c,int w,int h,const Palette& p){ paint(c,w,h,p); },{},
            [this](const dock::SurfaceInput& e){ return input(e); },{}};
}
}
