#include "xn/dock.hpp"
#include "native_runtime.hpp"
#include "workspace_desktop_host.hpp"
#include "form_desktop.hpp"
#include "workspace_commands.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <utility>

namespace xn::dock::detail {
struct Session {
    std::wstring title;
    std::function<ui::Theme()> theme;
    std::map<PanelId,Panel> panels;
    std::vector<PanelId> order;
    std::map<PanelId,NativeRuntime> children;
    std::map<PanelId,std::unique_ptr<ui::FormView>> forms;
    std::map<int,Node> hosts;
    std::vector<std::vector<PanelId>> initial;
    std::filesystem::path layoutFile;
    std::optional<WindowFrame> initialFrame;
    std::unique_ptr<DesktopHost> platform;
    int nextHost = 1;
    bool running = false, quit = false;
    WorkspaceCallbacks callbacks;
    WorkspaceCommands commands;
    ui::MenuItems appMenus;
    ui::MenuActions menuActions;
    std::wstring menuTitle, resetCaption;
    std::vector<PanelId> menuPanels;
    TabPolicy tabPolicy;
    PanelId reorder = 0;
    PanelId drag = 0;
    PanelId closingTab = 0;
    int closeOwner = 0;
    std::optional<ScreenPoint> dragScreen;
    int overlayHost = 0;
    DockOverlay drawn{};
    ui::Palette overlayPalette = ui::darkPalette;
    struct Preview {
        int host;
        PanelId leaf;
        Zone zone;
        Rect bounds;
    };
    std::optional<Preview> preview;
    struct Drop {
        int host = 0;
        Node* target = nullptr; // Used only during this event, before changing the layout.
        Zone zone = Zone::tabs;
        DockOverlay overlay{};
        bool detach = false;
        PanelId reorder = 0;
    };
    struct DividerDrag {
        int host, offset;
        PanelId left, right;
        double original;
    };
    std::optional<DividerDrag> divider;
    Point down{};
    int owner(PanelId id) {
        for (auto& [host,node] : hosts) if (node.findPanel(id)) return host;
        return 0;
    }
    int newHost() {
        const int id = nextHost++;
        if (!platform->createHost(id,title)) return 0;
        hosts.try_emplace(id);
        return id;
    }
    bool saveLayout() const {
        std::vector<WindowSnapshot> windows;
        for (const auto& [id, root] : hosts) {
            auto frame = platform->captureFrame(id);
            if (!frame) return false;
            windows.push_back({std::move(*frame), root});
        }
        return replaceLayout(layoutFile, windows);
    }
    void arrange(int host,bool captionsOnly=false) {
        auto it = hosts.find(host);
        if (it == hosts.end()) return;
        if (!captionsOnly) preview.reset();
        auto areas = layout(it->second,platform->bounds(host));
        std::vector<DesktopTab> tabs;
        std::set<PanelId> shown;
        for (const auto& a : areas) {
            const auto count = static_cast<int>(a.group->visibleTabs());
            if (!count) continue;
            const int height = std::min(a.bounds.h, platform->chromePixels(28));
            int index=0;
            const auto first = tabs.size();
            const auto previewTabs=reorder && a.group->findPanel(drag)
                ? tabPolicy.reordered(*a.group,drag,reorder) : std::vector<PanelId>{};
            for (auto panel : previewTabs.empty() ? a.group->tabs : previewTabs) {
                if (a.group->hidden.count(panel)) continue;
                const auto tab=tabBounds(a,index++,platform->chromePixels(140),height);
                const auto& definition=panels.at(panel);
                tabs.push_back({tab,panel,definition.title,panel==a.group->active,{},
                                tabCloseBounds(tab,tabPolicy.enabled(panel,menuPanels)),definition.icon});
            }
            tabs[first].strip = {a.bounds.x, a.bounds.y, a.bounds.w, height};
            auto panel = a.group->active;
            if (captionsOnly || !panel || !children.count(panel)) continue;
            shown.insert(panel);
            platform->place(panel,host,{a.bounds.x,a.bounds.y+height,a.bounds.w,a.bounds.h-height},true);
        }
        if (!captionsOnly) for (auto& [id,child] : children)
            if (!shown.count(id) && it->second.findPanel(id)) platform->place(id,host,{},false);
        platform->tabs(host,tabs);
    }
    bool repaintSurface(PanelId id,std::optional<SurfaceRect> region) {
        if (!running || quit || !platform || !children.count(id) ||
            !std::holds_alternative<Surface>(panels.at(id).content)) return false;
        return platform->repaintSurface(id,region);
    }
    void refresh() {
        const auto style = theme ? theme() : ui::Theme{};
        platform->artwork = style.artwork;
        overlayPalette = style.mode==ui::ThemeMode::dark ? style.dark : style.light;
        for (auto& [id,root] : hosts) {
            arrange(id);
            platform->showHost(id,id == 1 || root.hasVisiblePanels());
        }
        for (auto& [id,child] : children) if (child.callbacks) child.update(platform->state(id));
        for (auto& entry : platform->formWindows) entry.second->resumeFocus();
        if (dragScreen) {
            drawn={}; // A theme or panel change may require repainting identical guide geometry.
            track(*dragScreen);
        }
    }
    bool transfer(PanelId panel,int source,int dest,Node& target,Placement placement) {
        auto& root = hosts.at(source);
        auto* from = root.findPanel(panel);
        if (from->hidden.count(panel) || !movePanel(root,*from,panel,target,placement)) return false;
        clearDrag();
        refresh(); // Transfer children before releasing their old host.
        if (source != 1 && !root.first && root.tabs.empty()) { hosts.erase(source); platform->destroyHost(source); }
        return true;
    }
    bool dock(PanelId panel,PanelId target,Placement placement) {
        const int source=owner(panel), dest=owner(target);
        if (!running || !source || !dest || panel==target) return false;
        auto& group=*hosts.at(dest).findPanel(target);
        return !group.hidden.count(target) && transfer(panel,source,dest,group,placement);
    }
    bool floatPanel(PanelId panel, std::optional<ScreenPoint> screen = {}) {
        const auto source = owner(panel);
        if (!running || !source) return false;
        auto& root = hosts.at(source);
        auto* from = root.findPanel(panel);
        if (from->hidden.count(panel) || (source != 1 && !root.first && root.tabs.size()==1)) return false;
        const int dest = newHost();
        if (!dest) return false;
        if (!movePanel(root,*from,panel,hosts.at(dest),Placement::tabs)) {
            hosts.erase(dest); platform->destroyHost(dest); return false;
        }
        clearDrag();
        if (screen) platform->positionFloat(dest,*screen);
        refresh();
        return true;
    }
    void press(int host, Point local) {
        clearDrag();
        divider.reset();
        std::vector<DockDivider> bars;
        auto areas=layout(hosts.at(host),platform->bounds(host),nullptr,&bars);
        for (const auto& bar:bars) {
            if (!bar.bounds.contains(local)) continue;
            const bool horizontal=bar.branch->axis==Axis::horizontal;
            const int pos=horizontal ? local.x-bar.bounds.x : local.y-bar.bounds.y;
            const int offset=pos-bar.range.first(bar.branch->ratio);
            if (offset<0 || offset>=bar.range.handle) continue;
            auto firstId=[](Node* n){while (n->first) n=n->first.get(); return n->tabs.front();};
            divider=DividerDrag{host,offset,firstId(bar.branch->first.get()),firstId(bar.branch->second.get()),bar.branch->ratio};
            return;
        }
        const auto hit=hitTab(areas,local,platform->chromePixels(140),platform->chromePixels(28));
        if (!hit.panel) return;
        if (onCloseButton(hit,local)) {
            closeOwner=host; closingTab=hit.panel;
            closeFeedback(closingTab);
        } else {
            drag=hit.panel;
            down=local;
            if (!tabPolicy.reorderable(drag)) {
                hosts.at(host).findPanel(drag)->active=drag;
                refresh();
            }
        }
    }
    bool onCloseButton(TabHit hit, Point p) const {
        return hit.panel && tabCloseBounds(hit.bounds,tabPolicy.enabled(hit.panel,menuPanels)).contains(p);
    }
    bool closeHit(int host,Point p) {
        if (host!=closeOwner) return false;
        const auto hit=hitTab(layout(hosts.at(host),platform->bounds(host)),p,
                              platform->chromePixels(140),platform->chromePixels(28));
        return hit.panel==closingTab && onCloseButton(hit,p);
    }
    void closeFeedback(PanelId panel) {
        if (platform->pressedClose!=panel) {
            platform->pressedClose=panel;
            platform->redrawTabs(closeOwner);
        }
    }
    void showOverlay(int host, const DockOverlay& parts) {
        if (host==overlayHost && parts==drawn) return;
        if (overlayHost && overlayHost!=host) platform->overlay(overlayHost,{},overlayPalette);
        if (host) platform->overlay(host,parts,overlayPalette);
        overlayHost=host;
        drawn=parts;
    }
    void previewOrder(PanelId target) {
        if (reorder==target) return;
        reorder=target;
        if (int host=owner(drag)) arrange(host,true);
    }
    void clearDrag() {
        previewOrder(0);
        if (closingTab) { closeFeedback(0); closingTab=0; closeOwner=0; }
        showOverlay(0,{});
        drag=0;
        dragScreen.reset();
        preview.reset();
    }
    Drop locate(int source, ScreenPoint screen) {
        Drop drop;
        const auto& sourceRoot=hosts.at(source);
        const bool singleFloat=source!=1 && !sourceRoot.first && sourceRoot.tabs.size()==1;
        const int dest=platform->hostAt(screen,singleFloat ? source : 0);
        if (!dest) { drop.detach=true; return drop; }
        auto& root=hosts.at(dest);
        const Rect bounds=platform->bounds(dest);
        const Point p=platform->fromScreen(dest,screen);
        const auto* from=hosts.at(source).findPanel(drag);
        for (auto area:layout(root,bounds)) {
            if (!area.bounds.contains(p)) continue;
            const bool own=area.group==from;
            const auto count=area.group->visibleTabs();
            const bool sides=count && (!own || count>1);
            Rect body=area.bounds;
            const int header=std::min(body.h,platform->chromePixels(28));
            body.y+=header;
            body.h-=header;
            if (own && p.y<body.y && tabPolicy.reorderable(drag)) {
                const auto tab=hitTab({area},p,platform->chromePixels(140),header);
                if (tab.panel!=drag && tabPolicy.reorderable(tab.panel)) drop.reorder=tab.panel;
                break;
            }
            const auto guides=dockGuides(body,!own,sides,platform->chromePixels(100)/100.);
            if (sides && body.contains(p)) drop.zone=dropZone(body,p);
            for (const auto& guide:guides) if (guide.bounds.contains(p)) drop.zone=guide.zone;
            Rect outline{};
            if (!own || (sides && drop.zone!=Zone::tabs)) {
                drop.target=area.group;
                // Keep pointer motion inside a tile cheap for large workspaces.
                const PanelId leaf=area.group->tabs.empty() ? 0 : area.group->tabs.front();
                if (!preview || preview->host!=dest || preview->leaf!=leaf || preview->zone!=drop.zone)
                    preview=Preview{dest,leaf,drop.zone,previewDrop(root,bounds,*from,drag,*area.group,drop.zone)};
                outline=preview->bounds;
            } else {
                drop.detach=body.contains(p);
            }
            drop.host=dest;
            drop.overlay=dockOverlay(guides,drop.target ? std::optional<Zone>{drop.zone} : std::nullopt,
                                     outline,platform->chromePixels(3));
            break;
        }
        return drop;
    }
    bool tracking(int source, ScreenPoint screen) {
        if (!dragScreen) {
            const auto p=platform->fromScreen(source,screen);
            if (std::abs(p.x-down.x)+std::abs(p.y-down.y)<platform->chromePixels(6)) return false;
        }
        dragScreen=screen;
        return true;
    }
    void track(ScreenPoint screen) {
        const int source=owner(drag);
        if (!source || !tracking(source,screen)) return;
        const auto drop=locate(source,screen);
        previewOrder(drop.reorder);
        showOverlay(drop.host,drop.overlay);
    }
    void moveDivider(int host, Point local, bool cancel=false) {
        if (!divider || divider->host!=host || !hosts.count(host)) return;
        std::vector<DockDivider> bars;
        layout(hosts.at(host),platform->bounds(host),nullptr,&bars);
        for (const auto& bar:bars) {
            if (!bar.branch->first->findPanel(divider->left) || !bar.branch->second->findPanel(divider->right)) continue;
            const int pos=bar.branch->axis==Axis::horizontal ? local.x-bar.bounds.x : local.y-bar.bounds.y;
            bar.branch->ratio=cancel ? divider->original : bar.range.moved(pos-divider->offset,bar.branch->ratio);
            arrange(host);
            break;
        }
    }
    void release(int eventHost, Point local, ScreenPoint screen) {
        if (closingTab) {
            const auto panel=closingTab;
            const bool hide=closeHit(eventHost,local);
            clearDrag();
            if (hide) setVisible(panel,false);
            return;
        }
        if (divider) {
            const int host=divider->host;
            if (hosts.count(host)) moveDivider(host,host==eventHost ? local : platform->fromScreen(host,screen));
            divider.reset(); return;
        }
        const auto panel = drag;
        if (!panel) return;
        const auto source = owner(panel);
        if (!source || !tracking(source,screen)) {
            clearDrag();
            if (source && tabPolicy.reorderable(panel)) {
                auto* node=hosts.at(source).findPanel(panel);
                if (node->active!=panel) { node->active=panel; refresh(); }
            }
            return;
        }
        const auto drop=locate(source,screen);
        clearDrag();
        if (drop.reorder) {
            tabPolicy.move(*hosts.at(source).findPanel(panel),panel,drop.reorder);
            arrange(source,true);
        } else if (drop.target) transfer(panel,source,drop.host,*drop.target,drop.zone);
        else if (drop.detach) {
            if (source!=1 && !hosts.at(source).first && hosts.at(source).tabs.size()==1)
                platform->positionFloat(source,screen);
            else floatPanel(panel,screen);
        }
    }
    bool setVisible(PanelId id,bool visible) {
        if (!running || quit) return false;
        if (const int h=owner(id); !visible && h && !hosts.at(h).findPanel(id)->hidden.count(id)
            && !tabPolicy.allowClose(id)) return false;
        const int host=owner(id);
        if (quit || !host) return false;
        auto* group=hosts.at(host).findPanel(id);
        if (visible == !group->hidden.count(id)) return true;
        clearDrag();
        group->setTabVisible(id,visible);
        refresh();
        if (platform->viewMenu) platform->syncViewMenu();
        return true;
    }
    void close(int host) {
        if (quit || !hosts.count(host)) return;
        const bool primary = host == 1;
        const auto decision = callbacks.decide({primary ? CloseSource::primaryWindow : CloseSource::floatingWindow, primary});
        if (decision == CloseDecision::cancel) return;
        clearDrag();
        if (primary || decision == CloseDecision::exitWorkspace) { quit = true; return; }
        // The application can redock the last tab or reset the layout while deciding.
        auto it = hosts.find(host);
        if (it == hosts.end()) return;
        auto* target = layout(hosts.at(1),platform->bounds(1)).front().group;
        auto merge = [&](auto& visit,Node& n)->void {
            if (n.first) { visit(visit,*n.first); visit(visit,*n.second); return; }
            target->tabs.insert(target->tabs.end(),n.tabs.begin(),n.tabs.end());
            target->hidden.insert(n.hidden.begin(),n.hidden.end());
        };
        merge(merge,it->second);
        if (!target->active) target->active=target->firstVisibleTab();
        hosts.erase(it);
        refresh();
        platform->destroyHost(host);
    }
};
}

namespace xn::dock {
Workspace::Workspace(std::wstring title,std::function<ui::Theme()> theme) : session_(std::make_unique<detail::Session>()) {
    session_->title=std::move(title);
    session_->theme=std::move(theme);
}
Workspace::~Workspace() = default;
bool Workspace::addPanel(Panel panel) {
    auto& s=*session_;
    if (s.running || panel.id<=0 || panel.title.empty()) return false;
    if (auto* form=std::get_if<ui::Form>(&panel.content); form && !ui::supportsDesktopForm(*form)) return false;
    if (auto* surface=std::get_if<Surface>(&panel.content);surface && !surface->paint) return false;
    const auto id=panel.id;
    if (!s.panels.emplace(id,std::move(panel)).second) return false;
    s.order.push_back(id);
    return true;
}
bool Workspace::setLayoutFile(std::filesystem::path path) {
    return !session_->running && detail::configureLayoutPath(session_->layoutFile, std::move(path));
}
bool Workspace::setCaptions(const WorkspaceCaptions& captions) {
    auto& s=*session_;
    if (!s.running || !s.platform || !detail::validCaptions(captions,!s.menuTitle.empty(),s.panels)) return false;
    s.title=captions.title;
    s.platform->menuTitle=s.menuTitle=captions.viewMenu;
    s.resetCaption=captions.resetLayout;
    for (const auto& [id,title] : captions.panels) s.panels.at(id).title=title;
    for (const auto& entry : s.hosts) {
        s.platform->setHostTitle(entry.first,s.title);
        s.arrange(entry.first,true);
    }
    s.platform->captionsChanged();
    return true;
}

bool Workspace::setMenuBar(ui::MenuItems menus,ui::MenuActions actions) {
    auto& s=*session_;
    if (s.running || (!menus.empty() && !actions.invoke) || !detail::validMenu(menus,true)) return false;
    s.appMenus=std::move(menus);
    s.menuActions=std::move(actions);
    return true;
}
bool Workspace::showMenu(PanelId panel,ui::MenuPoint screen,ui::MenuItems items,ui::MenuActions actions) {
    auto& s=*session_;
    if (!s.running || !s.platform || !s.children.count(panel) || !s.platform->state(panel).visible ||
        !actions.invoke || items.empty() || !detail::validMenu(items)) return false;
    return s.platform->popup(panel,screen,detail::resolveMenu(items,actions));
}
bool Workspace::setViewMenu(std::wstring title, std::vector<PanelId> panels, std::wstring resetCaption) {
    auto& s = *session_;
    if (s.running || !detail::validViewMenu(title, panels, resetCaption, s.panels)) return false;
    s.menuTitle = std::move(title);
    s.menuPanels = std::move(panels);
    s.resetCaption = std::move(resetCaption);
    return true;
}
ui::FormView* Workspace::form(PanelId id) const {
    auto it = session_->forms.find(id);
    return it == session_->forms.end() ? nullptr : it->second.get();
}
bool Workspace::floatPanel(PanelId id) { return session_->floatPanel(id); }
bool Workspace::dockPanel(PanelId id,PanelId target,Placement placement) { return session_->dock(id,target,placement); }
bool Workspace::isPanelVisible(PanelId id) const {
    auto& s=*session_;
    auto host=s.owner(id);
    return host && !s.hosts.at(host).findPanel(id)->hidden.count(id);
}
bool Workspace::isPanelFloating(PanelId id) const { return session_->owner(id) > 1; }
bool Workspace::setPanelVisible(PanelId id,bool visible) {
    return session_->setVisible(id,visible);
}
bool Workspace::activatePanel(PanelId id,FocusPolicy focus) {
    auto& s=*session_;
    const int host=s.owner(id);
    if (!s.running || s.quit || !host || s.drag || s.closingTab || s.divider) return false;
    auto* group=s.hosts.at(host).findPanel(id);
    if (group->hidden.count(id)) return false;
    if (group->active!=id) {
        group->active=id;
        s.arrange(host);
        for (auto& [panel,child]:s.children)
            if (child.callbacks && s.owner(panel)==host) child.update(s.platform->state(panel));
    }
    // A native viewport callback may have changed the layout again.
    if (s.quit || tabGroup(id).active!=id) return false;
    if (focus==FocusPolicy::restore) s.platform->focusChild(id);
    return true;
}
bool Workspace::setTabActions(PanelId id,TabActions actions) {
    if (session_->running || !session_->panels.count(id)) return false;
    session_->tabPolicy.actions[id]=std::move(actions);
    return true;
}
bool Workspace::setPanelTitle(PanelId id,std::wstring title) {
    auto& s=*session_;
    return setCaptions({s.title,s.menuTitle,s.resetCaption,{{id,std::move(title)}},{}});
}
TabGroup Workspace::tabGroup(PanelId id) const {
    auto& s=*session_;
    const int host=s.owner(id);
    return detail::visibleGroup(s.running && host ? s.hosts.at(host).findPanel(id) : nullptr);
}
bool Workspace::moveTab(PanelId id,PanelId target) {
    auto& s=*session_;
    const int host=s.owner(id);
    if (!s.running || !host || s.drag || s.closingTab || s.divider ||
        !s.tabPolicy.move(*s.hosts.at(host).findPanel(id),id,target)) return false;
    s.arrange(host,true);
    return true;
}
bool Workspace::setPanelClosable(PanelId id,bool closable) {
    if (session_->running || !session_->panels.count(id)) return false;
    session_->tabPolicy.overrides[id]=closable;
    return true;
}
bool Workspace::resetLayout() {
    auto& s=*session_;
    if (!s.running || !s.hosts.count(1)) return false;
    s.clearDrag();
    std::vector<int> dest{1},old;
    for (auto& entry:s.hosts) if (entry.first!=1) old.push_back(entry.first);
    while (dest.size()<s.initial.size()) {
        auto id=s.newHost();
        if (!id) {
            for (auto host:dest) if (host!=1) {s.hosts.erase(host); s.platform->destroyHost(host);}
            return false;
        }
        dest.push_back(id);
    }
    if (s.initialFrame) s.platform->positionHost(1, *s.initialFrame);
    for (int host:old) s.hosts.erase(host);
    for (size_t i=0;i<dest.size();++i) {
        auto& root=s.hosts.at(dest[i]); root=Node{}; root.tabs=s.initial[i]; root.active=root.tabs.front();
    }
    s.refresh();
    for (int host:old) s.platform->destroyHost(host);
    if (s.platform->viewMenu) s.platform->syncViewMenu();
    return true;
}
bool Workspace::requestClose() {
    if (!session_->running || session_->quit ||
        session_->callbacks.decide({CloseSource::application,true})==CloseDecision::cancel) return false;
    session_->quit=true; return true;
}
bool Workspace::setCommands(std::vector<WorkspaceCommand> commands) {
    return !session_->running && session_->commands.set(std::move(commands));
}
void Workspace::repaint() { if (session_->running) session_->refresh(); }
bool Workspace::repaint(PanelId id) { return session_->repaintSurface(id,{}); }
bool Workspace::repaint(PanelId id,SurfaceRect rect) { return session_->repaintSurface(id,rect); }
int Workspace::run(std::vector<std::vector<PanelId>> windows) { return run(std::move(windows),{}); }
int Workspace::run(std::vector<std::vector<PanelId>> windows,const WorkspaceEvents& events) {
    using namespace std::chrono;
    auto& s=*session_;
    if (s.running || s.order.empty()) return 1;
    if (windows.empty()) windows.push_back(s.order);
    std::set<PanelId> ids;
    for (const auto& tabs:windows) {
        if (tabs.empty()) return 1;
        for (auto id:tabs) if (!s.panels.count(id) || !ids.insert(id).second) return 1;
    }
    if (ids.size()!=s.order.size() || !(s.platform=detail::openDesktopHost())) return 1;
    s.nextHost=1; s.quit=false; s.running=true; s.initial=windows;
    s.divider.reset(); s.drag=0;
    s.callbacks.events=&events;
    if (s.theme) s.platform->menuMode=s.theme().mode;
    s.platform->onFiles=events.onFiles;
    s.platform->appMenus=s.appMenus;
    s.platform->menuActions=s.menuActions;
    if (!s.menuTitle.empty()) {
        s.platform->menuTitle = s.menuTitle;
        s.platform->viewMenu = [this, &s] {
            detail::DesktopMenu items;
            for (auto id : s.menuPanels) {
                items.push_back({{s.panels.at(id).title, [this,id] { setPanelVisible(id, !isPanelVisible(id)); }},
                                 isPanelVisible(id)});
            }
            items.push_back({{}, false, true});
            items.push_back({{s.resetCaption, [this] { resetLayout(); }}});
            return items;
        };
    }
    bool ok=true;
    auto saved = s.layoutFile.empty() ? std::vector<detail::WindowLayout>{} : detail::loadLayout(s.layoutFile, s.order);
    s.initialFrame.reset();
    for (size_t i = 0; i < (saved.empty() ? windows.size() : saved.size()); ++i) {
        auto host=s.newHost();
        if (!host) {ok=false;break;}
        if (host == 1) s.initialFrame = s.platform->captureFrame(host);
        auto& root=s.hosts.at(host);
        if (!saved.empty()) {
            if (!s.platform->positionHost(host, saved[i].frame)) {ok=false;break;}
            root = std::move(saved[i].root);
        } else {
            root.tabs = windows[i]; root.active = root.tabs.front();
        }
    }
    for (auto id:s.order) {
        if (!ok) break;
        auto& content=s.panels.at(id).content;
        auto theme=s.theme ? s.theme() : ui::Theme{};
        if (!s.platform->createChild(id,s.owner(id),std::get_if<Surface>(&content),
                theme.mode==ui::ThemeMode::dark ? theme.dark : theme.light)) {ok=false;break;}
        auto& child=s.children[id];
        if (auto* definition=std::get_if<ui::Form>(&content)) {
            auto window = desktop::embed(s.platform->state(id).handle);
            if (!window) { ok=false; break; }
            window->closePanel = [&,id]{ if (auto h=s.owner(id)) s.close(h); };
            auto form = *definition;
            if (s.theme) form.theme = theme;
            s.forms[id] = ui::mountDesktopForm(std::move(form),*window);
            s.platform->formWindows[id] = std::move(window);
        }
        if (auto* native=std::get_if<NativePanel>(&content)) child.create(*native,s.platform->state(id));
    }
    if (ok) {
        s.platform->events.close=[&](int h){ s.close(h); };
        s.platform->events.stopping=[&]{ return s.quit; };
        s.platform->events.resized=[&](int h){
            s.arrange(h);
            if (s.dragScreen) s.track(*s.dragScreen);
        };
        s.platform->events.press=[&](int h,Point p){ s.press(h,p); return s.closingTab || s.drag || s.divider.has_value(); };
        s.platform->events.motion=[&](int h,Point local,detail::ScreenPoint screen){
            if (s.closingTab) s.closeFeedback(s.closeHit(h,local) ? s.closingTab : 0);
            else if (s.divider) s.moveDivider(h,local);
            else if (s.drag) s.track(screen);
        };
        s.platform->events.release=[&](int h,Point local,detail::ScreenPoint screen){ s.release(h,local,screen); };
        s.platform->events.cancel=[&]{
            const bool active = s.divider.has_value() || s.drag || s.closingTab;
            if (s.divider) s.moveDivider(s.divider->host,{},true);
            s.divider.reset(); s.clearDrag();
            return active;
        };
        if (!s.commands.empty() || events.onShortcut) s.platform->events.command=[&](ui::Shortcut key) {
            return !s.quit && (detail::routeShortcut(events,key) || s.commands.invoke(s.commands.find(key)));
        };
        s.platform->events.quit=[&]{ requestClose(); };
        s.refresh();
        if (events.onOpened) events.onOpened();
        const auto interval=milliseconds(std::max(1u,events.frameIntervalMs));
        while (!s.quit) {
            const auto deadline=steady_clock::now()+interval;
            if (events.onTick) events.onTick();
            for (auto& [id,child]:s.children) {
                if (s.quit) break;
                if (child.callbacks) {child.update(s.platform->state(id)); child.frame();}
            }
            if (!s.quit) s.platform->dispatchUntil(deadline);
        }
        if (events.onClosing) events.onClosing();
        if (!s.layoutFile.empty()) ok = s.saveLayout();
    }
    s.clearDrag();
    s.platform->events={};
    s.platform->formWindows.clear();
    s.forms.clear();
    for (auto& [id,child]:s.children) {child.destroy(); s.platform->destroyChild(id);}
    s.children.clear();
    for (auto& entry:s.hosts) s.platform->destroyHost(entry.first);
    s.hosts.clear(); s.platform.reset(); s.callbacks.events=nullptr; s.running=false;
    return ok ? 0 : 1;
}
}
