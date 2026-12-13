#pragma once

#include "xn/dock.hpp"
#include <utility>
#include <set>

namespace xn::dock::detail {
inline bool routeShortcut(const WorkspaceEvents& events,ui::Shortcut key) {
    if (!events.onShortcut) return false;
    if (key.key!=27 && (!(key.ctrl || key.alt) ||
        !((key.key>=L'A' && key.key<=L'Z') || (key.key>=L'0' && key.key<=L'9')))) return false;
    return events.onShortcut(key);
}
template<class Panels>
bool validViewMenu(const std::wstring& title, const std::vector<PanelId>& ids,
                   const std::wstring& reset, const Panels& registered) {
    if (title.empty() || reset.empty() || ids.empty() || ids.size() >= 0xffff) return false;
    std::set<PanelId> seen;
    for (auto id : ids) if (!registered.count(id) || !seen.insert(id).second) return false;
    return true;
}

template<class Panels>
bool validCaptions(const WorkspaceCaptions& captions, bool hasMenu, const Panels& registered) {
    if (captions.viewMenu.empty()==hasMenu || captions.resetLayout.empty()==hasMenu) return false;
    std::set<PanelId> seen;
    for (const auto& [id,title] : captions.panels)
        if (title.empty() || !registered.count(id) || !seen.insert(id).second) return false;
    return true;
}

class WorkspaceCommands {
public:
    bool set(std::vector<WorkspaceCommand> commands) {
        for (size_t i=0;i<commands.size();++i) {
            auto& key=commands[i].shortcut;
            if (key.key>=L'a' && key.key<=L'z') key.key-=L'a'-L'A';
            if (!commands[i].invoke || !((key.key>=L'A' && key.key<=L'Z') || (key.key>=L'0' && key.key<=L'9'))) return false;
            for (size_t j=0;j<i;++j) if (same(key,commands[j].shortcut)) return false;
        }
        entries_=std::move(commands); return true;
    }
    int find(ui::Shortcut key) const {
        for (size_t i=0;i<entries_.size();++i) if (same(key,entries_[i].shortcut)) return static_cast<int>(i);
        return -1;
    }
    bool empty() const { return entries_.empty(); }
    bool invoke(int index) const {
        if (index<0 || static_cast<size_t>(index)>=entries_.size()) return false;
        entries_[index].invoke(); return true;
    }
private:
    static bool same(ui::Shortcut a,ui::Shortcut b) {
        return a.key==b.key && a.ctrl==b.ctrl && a.shift==b.shift && a.alt==b.alt;
    }
    std::vector<WorkspaceCommand> entries_;
};
struct WorkspaceCallbacks {
    const WorkspaceEvents* events=nullptr;
    bool asking=false;
    CloseDecision decide(CloseRequest request) {
        if (asking) return CloseDecision::cancel;
        if (!events || !events->onCloseRequest) return CloseDecision::proceed;
        asking=true;
        struct Reset {bool& asking; ~Reset(){asking=false;}} reset{asking};
        return events->onCloseRequest(request);
    }
};
}
