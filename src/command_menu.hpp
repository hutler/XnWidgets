#pragma once
#include "xn/menu.hpp"
#include "xn/surface.hpp"

namespace xn::dock::detail {
inline bool validMenu(const ui::MenuItems& items, bool bar = false) {
    for (const auto& item : items) {
        if (!item.children.empty()) {
            if (item.id || item.caption.empty() || !validMenu(item.children)) return false;
        } else if (bar || item.id < 0 || (item.id == 0) != item.caption.empty()) return false;
    }
    return true;
}
inline ui::MenuState menuState(const ui::MenuActions& actions,int id) {
    return actions.state ? actions.state(id) : ui::MenuState{};
}
inline void invokeMenu(const ui::MenuActions& actions,int id) {
    if (actions.invoke && menuState(actions,id).enabled) actions.invoke(id);
}
struct DesktopMenuItem {
    SurfaceAction action;
    bool checked = false, separator = false;
    std::vector<DesktopMenuItem> children;
    bool selectable() const { return bool(action.invoke) || !children.empty(); }
};
using DesktopMenu = std::vector<DesktopMenuItem>;
inline DesktopMenu resolveMenu(const ui::MenuItems& items,const ui::MenuActions& actions) {
    DesktopMenu out;
    for (const auto& item : items) {
        DesktopMenuItem row{{item.caption,{},item.icon}};
        if (!item.children.empty()) row.children=resolveMenu(item.children,actions);
        else if (!item.id) row.separator=true;
        else {
            const auto state=menuState(actions,item.id);
            row.checked=state.checked;
            if (state.enabled) row.action.invoke=[actions,id=item.id]{invokeMenu(actions,id);};
        }
        out.push_back(std::move(row));
    }
    return out;
}
// X11 uses one transient for all submenu levels. Native menu trackers own this state on Windows and macOS.
class MenuCursor {
    struct Parent { DesktopMenu rows; int selected; };
    std::vector<Parent> parents;
public:
    DesktopMenu rows;
    int selected=-1;
    void reset(DesktopMenu items={}) { parents.clear(); rows=std::move(items); selected=-1; }
    void step(int direction) {
        const int count=static_cast<int>(rows.size());
        int i=selected<0 && direction<0 ? 0 : selected;
        for (int n=0;n<count;++n) {
            i=(i+count+direction)%count;
            if (rows[i].selectable()) { selected=i; break; }
        }
    }
    bool enter() {
        if (selected<0 || rows[selected].children.empty()) return false;
        auto next=std::move(rows[selected].children);
        parents.push_back({std::move(rows),selected});
        rows=std::move(next); selected=-1; step(1); return true;
    }
    bool atRoot() const { return parents.empty(); }
    bool back() {
        if (parents.empty()) return false;
        auto& parent=parents.back();
        parent.rows[parent.selected].children=std::move(rows);
        selected=parent.selected;
        rows=std::move(parent.rows);
        parents.pop_back();
        return true;
    }
};
}
