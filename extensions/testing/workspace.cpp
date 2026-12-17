#include "xn/extensions/testing.hpp"
#include "dock_layout_file.hpp"
#include "dock_tab.hpp"
#include "workspace_commands.hpp"
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

namespace xn::testing {
namespace {
using namespace dock::detail;
using Hosts=std::map<int,WindowLayout>;
using Groups=std::vector<std::vector<dock::PanelId>>;

int logical(int pixels,int dpi) { return std::max(1,int(std::lround(pixels*96./dpi))); }
}

struct WorkspaceSession::State {
    Metrics metrics;
    WindowFrame frame;
    std::vector<PanelId> order;
    std::vector<dock::Panel> pending;
    std::map<PanelId,Session> forms;
    std::map<PanelId,SurfaceSession> surfaces;
    WorkspaceCommands commands;
    dock::WorkspaceEvents events;
    Groups initial;
    Hosts hosts;
    int nextWindow=1;
    PanelId focused=0;
    struct Body { int host; xn::Rect rect; };
    std::map<PanelId,Body> bodies;

    explicit State(Metrics m):metrics(std::move(m)) {
        if (metrics.dpi<48 || metrics.dpi>960 || metrics.width<1 || metrics.height<1 ||
            metrics.characterWidth<1 || metrics.lineHeight<1)
            throw std::invalid_argument("Invalid workspace metrics");
        auto pixels=[&](int units) {
            const double value=std::round(units*double(metrics.dpi)/96.);
            if (value>1000000) throw std::invalid_argument("Workspace exceeds XnDock dimensions");
            return std::max(1,int(value));
        };
        int w=pixels(metrics.width),h=pixels(metrics.height);
        frame={"headless",metrics.dpi,w,h,{0,0,w,h},false};
    }
    struct Location { int host=0; Node* group=nullptr; };
    Location locate(PanelId id) {
        for (auto& [host,w]:hosts)
            if (auto* group=w.root.findPanel(id)) return {host,group};
        return {};
    }
    SurfaceSession* surface(PanelId id) {
        auto it=surfaces.find(id);
        return it==surfaces.end()?nullptr:&it->second;
    }
    void focus(PanelId id) {
        if (focused==id) return;
        auto form=forms.find(focused);
        if (form!=forms.end()) form->second.cancelTreeDrag(form->second.focus());
        auto* previous=surface(std::exchange(focused,id));
        if (previous) previous->focus(false);
        // A focus-out callback may have hidden a panel or redirected focus.
        if (focused!=id) return;
        if (auto* next=surface(id)) next->focus(true);
    }
    void arrange() {
        bodies.clear();
        for (auto& [host,w]:hosts) {
            const auto& f=w.frame;
            const int width=logical(f.normal.w,f.dpi),height=logical(f.normal.h,f.dpi);
            for (const auto& area:xn::layout(w.root,{0,0,width,height})) {
                const auto id=area.group->active;
                auto r=area.bounds;
                constexpr int tabHeight=28;
                if (!id || r.w<=0 || r.h<=tabHeight) continue;
                r.y+=tabHeight; r.h-=tabHeight;
                bodies.emplace(id,Body{host,r});
                if (auto it=forms.find(id);it!=forms.end()) {
                    auto m=metrics;
                    m.width=r.w; m.height=r.h; m.dpi=f.dpi;
                    it->second.resize(std::move(m));
                }
            }
        }
        if (!bodies.count(focused)) focus(0);
    }
    void reset() {
        hosts.clear();
        nextWindow=1;
        for (const auto& ids:initial) {
            auto& w=hosts[nextWindow++];
            w.frame=frame;
            w.root.tabs=ids;
            w.root.active=ids.front();
        }
        arrange();
    }
    std::vector<WindowSnapshot> snapshots() const {
        std::vector<WindowSnapshot> result;
        for (const auto& [host,w]:hosts) result.push_back({w.frame,w.root});
        return result;
    }
    bool restore(std::vector<WindowLayout> windows) {
        if (hosts.empty() || windows.empty()) return false;
        Hosts next;
        int index=1;
        for (auto& w:windows) next.emplace(index++,std::move(w));
        hosts.swap(next);
        nextWindow=index;
        arrange();
        return true;
    }
};

WorkspaceSession::WorkspaceSession(Metrics m):state_(std::make_unique<State>(std::move(m))) {}
WorkspaceSession::~WorkspaceSession()=default;

bool WorkspaceSession::addPanel(dock::Panel panel) {
    auto& s=*state_;
    if (!s.hosts.empty() || panel.id<=0 || panel.title.empty() ||
        std::find(s.order.begin(),s.order.end(),panel.id)!=s.order.end() ||
        std::holds_alternative<dock::NativePanel>(panel.content)) return false;
    if (auto* surface=std::get_if<dock::Surface>(&panel.content); surface && !surface->paint) return false;
    s.order.push_back(panel.id);
    s.pending.push_back(std::move(panel));
    return true;
}

bool WorkspaceSession::setCommands(std::vector<dock::WorkspaceCommand> commands,
                                   std::function<bool(ui::Shortcut)> onShortcut) {
    if (!state_->hosts.empty() || !state_->commands.set(std::move(commands))) return false;
    state_->events.onShortcut=std::move(onShortcut);
    return true;
}

bool WorkspaceSession::open(Groups windows) {
    auto& s=*state_;
    if (!s.hosts.empty() || s.order.empty()) return false;
    if (windows.empty()) windows.push_back(s.order);
    std::set<PanelId> missing(s.order.begin(),s.order.end());
    for (const auto& ids:windows) {
        if (ids.empty()) return false;
        for (auto id:ids) if (!missing.erase(id)) return false;
    }
    if (!missing.empty()) return false;
    for (auto& panel:s.pending) {
        if (auto* f=std::get_if<ui::Form>(&panel.content))
            s.forms.try_emplace(panel.id,std::move(*f),s.metrics);
        else s.surfaces.try_emplace(panel.id,std::get<dock::Surface>(std::move(panel.content)));
    }
    s.pending.clear();
    s.initial=std::move(windows);
    s.reset();
    return true;
}

int WorkspaceSession::windowCount() const {return int(state_->hosts.size());}
int WorkspaceSession::windowOf(PanelId id) const {return state_->locate(id).host;}
bool WorkspaceSession::isPanelFloating(PanelId id) const {return windowOf(id)>1;}
bool WorkspaceSession::isPanelVisible(PanelId id) const {
    auto* group=state_->locate(id).group;
    return group && !group->hidden.count(id);
}
bool WorkspaceSession::setPanelVisible(PanelId id,bool visible) {
    auto* group=state_->locate(id).group;
    if (!group) return false;
    if (visible==!group->hidden.count(id)) return true;
    group->setTabVisible(id,visible);
    state_->arrange();
    return true;
}
dock::TabGroup WorkspaceSession::tabGroup(PanelId id) const {
    return dock::detail::visibleGroup(state_->locate(id).group);
}
bool WorkspaceSession::floatPanel(PanelId id) {
    auto& s=*state_;
    const auto from=s.locate(id);
    if (!from.group || from.group->hidden.count(id)) return false;
    auto& root=s.hosts.at(from.host).root;
    if (from.host!=1 && !root.first && root.tabs.size()==1) return false;
    WindowLayout window{s.frame,{}};
    if (!movePanel(root,*from.group,id,window.root,dock::Placement::tabs)) return false;
    s.hosts.emplace(s.nextWindow++,std::move(window));
    s.arrange();
    return true;
}
bool WorkspaceSession::dockPanel(PanelId id,PanelId target,dock::Placement placement) {
    auto& s=*state_;
    auto from=s.locate(id);
    if (!from.group || id==target || placement<dock::Placement::tabs || placement>dock::Placement::bottom) return false;
    auto* to=s.locate(target).group;
    auto& main=s.hosts.at(1).root;
    if (!target && placement==dock::Placement::tabs && !main.first && main.tabs.empty()) to=&main;
    if (!to || to->hidden.count(target)) return false;
    auto& root=s.hosts.at(from.host).root;
    if (!movePanel(root,*from.group,id,*to,placement)) return false;
    if (from.host!=1 && !root.first && root.tabs.empty()) s.hosts.erase(from.host);
    s.arrange();
    return true;
}
bool WorkspaceSession::resetLayout() {
    if (state_->hosts.empty()) return false;
    state_->reset();
    return true;
}

std::optional<Rect> WorkspaceSession::bounds(PanelId id) const {
    auto it=state_->bodies.find(id);
    if (it==state_->bodies.end()) return {};
    const auto& r=it->second.rect;
    return Rect{r.x,r.y,r.w,r.h};
}
Session* WorkspaceSession::form(PanelId id) const {
    auto it=state_->forms.find(id);
    return it==state_->forms.end()?nullptr:&it->second;
}
bool WorkspaceSession::activatePanel(PanelId id,dock::FocusPolicy focus) {
    auto* group=state_->locate(id).group;
    if (!group || group->hidden.count(id)) return false;
    if (group->active!=id) {
        group->active=id;
        state_->arrange();
    }
    if (focus==dock::FocusPolicy::restore && state_->bodies.count(id)) {
        state_->focus(id);
        if (auto* editor=form(id);editor && !editor->focus()) editor->tab();
    }
    return tabGroup(id).active==id;
}
bool WorkspaceSession::focusPanel(PanelId id) {
    if (!id) state_->focus(0);
    else if (!activatePanel(id,dock::FocusPolicy::restore)) return false;
    return state_->focused==id;
}
WorkspaceSession::PanelId WorkspaceSession::focusedPanel() const {return state_->focused;}

bool WorkspaceSession::send(int window,dock::SurfaceInput event) {
    auto& s=*state_;
    if (event.kind==dock::InputKind::key) return false;
    const bool down=event.kind==dock::InputKind::down || event.kind==dock::InputKind::doubleClick;
    auto* focused=s.surface(s.focused);
    const bool captured=focused && focused->captured();
    for (const auto& [id,body]:s.bodies) {
        const auto r=body.rect;
        if (body.host!=window || (captured ? id!=s.focused : !r.contains({event.x,event.y}))) continue;
        const auto target=id;
        if (down && !focusPanel(target)) return false;
        event.x-=r.x; event.y-=r.y; event.width=r.w; event.height=r.h;
        if (auto* session=form(target))
            return down && event.button==dock::MouseButton::primary && session->clickAt(event.x,event.y);
        return s.surface(target)->send(event);
    }
    return false;
}

bool WorkspaceSession::send(dock::KeyboardEvent event) {
    auto& s=*state_;
    if (!s.focused) return false;
    if (event.kind==dock::KeyboardKind::press) {
        const wchar_t key=event.key==dock::Key::escape ? 27 : static_cast<wchar_t>(event.key);
        ui::Shortcut shortcut{key,event.ctrl,event.alt,event.shift};
        if (routeShortcut(s.events,shortcut) || s.commands.invoke(s.commands.find(shortcut))) return true;
    }
    if (auto* session=form(s.focused)) return session->send(std::move(event));
    auto* surface=s.surface(s.focused);
    return surface && surface->send(std::move(event));
}

std::string WorkspaceSession::saveLayout() const {return encodeLayout(state_->snapshots());}
bool WorkspaceSession::restoreLayout(const std::string& bytes) {
    return state_->restore(decodeLayout(bytes,state_->order));
}
bool WorkspaceSession::saveLayoutFile(const std::filesystem::path& path) const {
    return !path.empty() && !state_->hosts.empty() && replaceLayout(path,state_->snapshots());
}
bool WorkspaceSession::restoreLayoutFile(const std::filesystem::path& path) {
    return !path.empty() && state_->restore(loadLayout(path,state_->order));
}
}
