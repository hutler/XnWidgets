#pragma once

#include "dock.hpp"
#include "xn/dock.hpp"
#include <algorithm>
#include <map>

namespace xn::dock::detail {
inline TabGroup visibleGroup(const Node* node) {
    TabGroup result;
    if (node) {
        result.active=node->active;
        for (auto id:node->tabs) if (!node->hidden.count(id)) result.tabs.push_back(id);
    }
    return result;
}

struct TabPolicy {
    std::map<PanelId,TabActions> actions;
    bool reorderable(PanelId id) const {
        auto it=actions.find(id);
        return it!=actions.end() && it->second.reorderable;
    }
    bool allowClose(PanelId id) const {
        auto it=actions.find(id);
        return it==actions.end() || !it->second.onCloseRequest || it->second.onCloseRequest();
    }
    // Compute a preview without touching the actual layout or the active ID.
    // Commit exactly this permutation on release. Hidden slots keep their positions.
    std::vector<PanelId> reordered(const Node& node, PanelId from, PanelId to) const {
        if (from==to || !reorderable(from) || !reorderable(to)) return {};
        auto ids=visibleGroup(&node).tabs;
        auto a=std::find(ids.begin(),ids.end(),from), b=std::find(ids.begin(),ids.end(),to);
        if (a==ids.end() || b==ids.end()) return {};
        if (a<b) std::rotate(a,a+1,b+1);
        else std::rotate(b,a,a+1);
        auto result=node.tabs;
        auto next=ids.begin();
        for (auto& id:result) if (!node.hidden.count(id)) id=*next++;
        return result;
    }
    bool move(Node& node,PanelId from,PanelId to) const {
        auto order=reordered(node,from,to);
        if (order.empty()) return false;
        node.tabs=std::move(order);
        return true;
    }
    std::map<PanelId,bool> overrides;
    bool enabled(PanelId panel,const std::vector<PanelId>& menuPanels) const {
        const auto it=overrides.find(panel);
        if (it!=overrides.end()) return it->second;
        return std::find(menuPanels.begin(), menuPanels.end(), panel)!=menuPanels.end();
    }
};

inline Rect tabBounds(const Area& a, int index, int maxWidth, int height) {
    const int count=std::max(1,static_cast<int>(a.group->visibleTabs()));
    const int w=std::min(maxWidth,a.bounds.w/count);
    return {a.bounds.x+index*w,a.bounds.y,w,std::min(height,a.bounds.h)};
}

inline Rect tabCloseBounds(Rect tab, bool enabled) {
    // Leave room to grab short tabs even when several share a narrow pane.
    if (!enabled || tab.h<8 || tab.w<tab.h+tab.h/2) return {};
    const int inset=std::max(1,tab.h/8);
    const int side=tab.h-2*inset;
    return {tab.x+tab.w-inset-side,tab.y+inset,side,side};
}

struct TabHit { PanelId panel=0; Rect bounds{}; };
inline TabHit hitTab(const std::vector<Area>& areas, Point p, int maxWidth, int height) {
    for (const auto& a:areas) {
        if (!a.bounds.contains(p) || p.y>=a.bounds.y+height) continue;
        int index=0;
        for (auto id:a.group->tabs) {
            if (a.group->hidden.count(id)) continue;
            const auto tab=tabBounds(a,index++,maxWidth,height);
            if (tab.contains(p)) return {id,tab};
        }
    }
    return {};
}

template<class Line>
void drawCloseMark(Rect button, bool pressed, Line line) {
    if (!button.w) return;
    const int inset=button.w/3;
    const int x=button.x+inset, y=button.y+inset;
    const int endX=button.x+button.w-inset-1, endY=button.y+button.h-inset-1;
    if (pressed) {
        const int x1=button.x+1,y1=button.y+1,x2=button.x+button.w-2,y2=button.y+button.h-2;
        line(x1,y1,x2,y1); line(x2,y1,x2,y2); line(x2,y2,x1,y2); line(x1,y2,x1,y1);
    }
    for (int i=0;i<std::max(1,button.w/13);++i) {
        line(x+i,y,endX+i,endY);
        line(x+i,endY,endX+i,y);
    }
}
}
