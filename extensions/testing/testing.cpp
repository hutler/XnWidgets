#include "xn/extensions/testing.hpp"
#include "desktop_host.hpp"
#include "surface_keys.hpp"
#include "desktop_collection.hpp"
#include <codecvt>
#include <locale>
#include <stdexcept>

namespace xn::ui { std::unique_ptr<FormView> mountTestForm(Form,desktop::Window&); }
namespace xn::testing {
namespace {
using Codec=std::conditional_t<sizeof(wchar_t)==2,std::codecvt_utf8_utf16<wchar_t>,std::codecvt_utf8<wchar_t>>;
using Text=std::wstring_convert<Codec>;
int count(const std::string& s) {
    return int(std::count_if(s.begin(),s.end(),[](unsigned char c){return (c&192)!=128;}));
}
}
struct Session::Host : desktop::Window {
    Metrics m;
    desktop::Content content;
    int current=-1;
    bool done=false;
    std::unique_ptr<ui::FormView> mounted;
    void close() override { done=true; }
    void topmost(bool) override {}
    void setTitle(const std::string&) override {}
    void redrawItem(int) override {}
    void focus(int i) override {
        if (current!=i && current>=0 && current<int(content.items.size())) {
            auto& old=content.items[current];
            if (old.collection) old.collection->cancelPress();
        }
        current=i;
    }
    int focusedItem() const override { return current; }
    void present(const desktop::Content& c) override {
        content=c;
        for (auto& item:content.items) if (item.collection) {
            item.collection->openEditor=[this,id=item.id] {
                const int i=find(id);
                if (enabled(i)) focus(i);
            };
        }
        layout();
    }
    void layout() {
        if (m.width<=0 || m.height<=0 || m.dpi<=0 || m.characterWidth<=0 || m.lineHeight<=0)
            throw std::invalid_argument("Invalid form metrics");
        content.fontSize=m.lineHeight;
        content.measure(content.root,[&](const std::string& s){return count(s)*m.characterWidth;});
        content.arrange(m.width,m.height);
        for (auto& t:content.items) if (t.visible && t.collection) t.collection->resize(t.width,t.height,content.scale);
        if (current>=0 && !enabled(current)) focus(-1);
    }
    ui::detail::DesktopCollection* peer(ui::Id id) const {
        int i=find(id);
        // mountTestForm always uses mountCollection, including on Windows.
        return enabled(i) ? static_cast<ui::detail::DesktopCollection*>(content.items[i].collection.get()) : nullptr;
    }
    ui::detail::DesktopCollection* tree(ui::Id id) const {
        auto* rows=peer(id);
        return rows && rows->isTree() ? rows : nullptr;
    }
    int find(ui::Id id) const {
        for (int i=0;i<int(content.items.size());++i) {
            auto& item=content.items[i];
            if (id>0 && item.id==id && item.visible && (!item.tab || item.selected)) return i;
        }
        return -1;
    }
    bool enabled(int i) const {
        if (done || i<0 || i>=int(content.items.size())) return false;
        auto& t=content.items[i];
        return t.visible && t.enabled && !t.stepButton && (!t.tab || t.selected) &&
            (t.button || t.editable || t.combo || t.slider || t.collection || t.tiles || t.divider || t.checkbox || t.radio);
    }
    desktop::FormRect visible(const desktop::Item& t) const {
        auto r=t.rect().inside({0,0,m.width,m.height});
        return t.port<0 ? r : r.inside(content.ports[t.port].clip);
    }
};
Session::Session(ui::Form f,Metrics metrics):host_(std::make_unique<Host>()) {
    host_->m=std::move(metrics);
    host_->mounted=ui::mountTestForm(std::move(f),*host_);
}
Session::~Session()=default;
ui::FormView& Session::view(){ return *host_->mounted; }
void Session::resize(Metrics m){ host_->m=std::move(m);host_->layout(); }
std::optional<Rect> Session::bounds(ui::Id id) const {
    int i=host_->find(id);
    if (i<0) return {};
    auto r=host_->content.items[i].rect();
    return Rect{r.x,r.y,r.w,r.h};
}
bool Session::clipped(ui::Id id) const {
    int i=host_->find(id);
    if (i<0) return false;
    auto& t=host_->content.items[i];
    auto r=host_->visible(t);
    return r.w<t.width || r.h<t.height || (!t.iconOnly && (count(t.text)*host_->m.characterWidth+t.iconSize>r.w ||
        (!t.text.empty() && host_->m.lineHeight>r.h)));
}
ui::Id Session::focus() const {
    return host_->current<0 ? 0 : host_->content.items.at(host_->current).id;
}
bool Session::tab(bool back) {
    int n=int(host_->content.items.size());
    for (int step=1;step<=n;++step) {
        int i=((host_->current<0 && back ? 0 : host_->current)+n+(back ? -step : step))%n;
        if (host_->enabled(i)) {host_->focus(i);return true;}
    }
    return false;
}
bool Session::edit(ui::Id id,const std::wstring& s) {
    int i=host_->find(id);
    if (!host_->enabled(i)) return false;
    auto& t=host_->content.items[i];
    if (!t.editable || (t.maxLength>0 && s.size()>size_t(t.maxLength))) return false;
    host_->focus(i);
    auto value=Text{}.to_bytes(s);
    t.text=value;
    host_->edited(i,value);
    return true;
}
bool Session::click(ui::Id id) {
    int i=host_->find(id);
    if (!host_->enabled(i)) return false;
    host_->focus(i);
    host_->activate(i);
    return true;
}
bool Session::clickAt(int x,int y) {
    for (int i=int(host_->content.items.size())-1;i>=0;--i) {
        if (!host_->enabled(i) || !host_->visible(host_->content.items[i]).contains(x,y)) continue;
        host_->focus(i);
        host_->activate(i);
        return true;
    }
    return false;
}
bool Session::send(dock::KeyboardEvent event) {
    using dock::Key;
    using dock::KeyboardKind;
    using ui::detail::TileKey;
    const auto id=focus();
    if (event.kind==KeyboardKind::cancel) return cancelTreeDrag(id);
    if ((event.kind!=KeyboardKind::press && event.kind!=KeyboardKind::repeat) ||
        event.alt || event.ctrl || event.meta) return false;
    if (event.key==Key::tab) return tab(event.shift);
    auto* rows=host_->peer(id);
    if (!rows || (!rows->isTree() && !rows->ranges())) return false;
    if (event.key==Key::escape) return cancelTreeRename(id) || cancelTreeDrag(id);
    if (rows->editor.id) return false;
    TileKey key;
    switch (event.key) {
    case Key::f2: return beginTreeRename(id,rows->selectedId());
    case Key::left: key=TileKey::left; break;
    case Key::right: key=TileKey::right; break;
    case Key::up: key=TileKey::up; break;
    case Key::down: key=TileKey::down; break;
    case Key::home: key=TileKey::home; break;
    case Key::end: key=TileKey::end; break;
    case Key::pageUp: key=TileKey::pageUp; break;
    case Key::pageDown: key=TileKey::pageDown; break;
    case Key::enter: key=TileKey::enter; break;
    default: return false;
    }
    rows->key(key,event.shift);
    return true;
}
bool Session::selectTree(ui::Id id,const std::vector<ui::Id>& ids) {
    auto* tree=host_->tree(id);
    if (!tree || tree->editor.id || !view().tree(id)) return false;
    const auto before=tree->selectedIds();
    const auto primary=tree->selectedId();
    if (!tree->selectIds(ids)) return false;
    host_->focus(host_->find(id));
    if ((primary!=tree->selectedId() || before!=tree->selectedIds()) && tree->changed) tree->changed();
    return true;
}
bool Session::beginTreeRename(ui::Id id,ui::Id node) {
    auto* tree=host_->tree(id);
    return tree && tree->beginRename(node);
}
bool Session::submitTreeRename(ui::Id id,std::wstring name) {
    auto* tree=host_->tree(id);
    return tree && tree->editor.id && tree->submitCell(std::move(name),0);
}
bool Session::cancelTreeRename(ui::Id id) {
    auto* tree=host_->tree(id);
    if (!tree || !tree->editor.id) return false;
    tree->editor.cancel();
    return true;
}
bool Session::beginTreeDrag(ui::Id id,ui::Id source) {
    auto* tree=host_->tree(id);
    if (!tree || !tree->beginTreeDrag(source)) return false;
    host_->focus(host_->find(id));
    return true;
}
bool Session::dropTree(ui::Id id,ui::Id target) {
    auto* tree=host_->tree(id);
    return tree && tree->dropTree(target);
}
bool Session::cancelTreeDrag(ui::Id id) {
    auto* tree=host_->tree(id);
    return tree && tree->cancelPress();
}
bool Session::selectTableRange(ui::Id id,ui::TableRange range) {
    auto* table=host_->peer(id);
    if (!table || !table->canSelectRange(range)) return false;
    host_->focus(host_->find(id));
    table->selectRange(range);
    return true;
}
std::optional<ui::TableRange> Session::tableRange(ui::Id id) const {
    auto* table=host_->peer(id);
    if (!table || !table->ranges() || table->cellSelection.row<0) return {};
    return table->cellSelection.range();
}
std::optional<std::wstring> Session::copyTableTsv(ui::Id id) const {
    auto* table=host_->peer(id);
    if (!table || table->editor.id) return {};
    return table->copyCells();
}
std::optional<table_tools::Result> Session::pasteTableTsv(ui::Id id,std::wstring_view text) {
    auto* table=host_->peer(id);
    if (!table) return {};
    return table->pasteRange(text);
}
bool Session::beginCell(ui::Id table,ui::Id row,int column) {
    auto* peer=host_->peer(table);
    if (!peer || peer->editor.id || !peer->editCell(row,column)) return false;
    host_->focus(host_->find(table));return true;
}
bool Session::submitCell(ui::Id table,std::wstring draft,int step) {
    auto* peer=host_->peer(table);
    if (!peer || step<-1 || step>1 || !peer->submitCell(std::move(draft),step)) return false;
    if (step && !peer->editor.id) tab(step<0);
    return true;
}
void Session::cancelCell(ui::Id table) {
    if (auto* peer=host_->peer(table)) peer->editor.cancel();
}
std::optional<Session::Draft> Session::draft(ui::Id table) const {
    auto* peer=host_->peer(table);
    if (!peer || !peer->editor.id) return {};
    auto& e=peer->editor;
    return Draft{e.id,e.column,e.value,e.error};
}

bool Session::closed() const { return host_->done; }
ui::IconRaster Session::snapshot() const {
    auto& m=host_->m;
    RasterCanvas c(m);
    c.fill(0,0,m.width,m.height,host_->content.background);
    for (auto& t:host_->content.items) if (t.visible) {
        auto r=host_->visible(t);
        if (!r.w || !r.h) continue;
        c.fill(r.x,r.y,r.w,r.h,t.background);
        int side=t.icon ? std::min({t.iconSize,r.h,r.w}) : 0;
        if (side) c.overlay(r.x,r.y,side,side,*t.icon);
        if (!t.iconOnly) c.text(r.x+side,r.y,r.w-side,r.h,Text{}.from_bytes(t.text),t.foreground);
        if (host_->current>=0 && &t==&host_->content.items[host_->current])
            c.fill(r.x,r.y+r.h-1,r.w,1,host_->content.accent);
    }
    return c.image();
}
struct SurfaceSession::State {
    dock::Surface surface;
    dock::detail::SurfaceKeys keys;
    bool focused=false,captured=false;
};
SurfaceSession::SurfaceSession(dock::Surface surface):state_(std::make_unique<State>()){state_->surface=std::move(surface);}
SurfaceSession::~SurfaceSession()=default;
bool SurfaceSession::captured() const {return state_->captured;}
bool SurfaceSession::focus(bool active) {
    state_->focused=active;
    bool dirty=state_->keys.focus(active ? &state_->surface : nullptr);
    if (!active && state_->captured) dirty|=send(dock::SurfaceInput{dock::InputKind::cancel});
    return dirty;
}
bool SurfaceSession::send(dock::KeyboardEvent event) {
    auto& keys=state_->keys;
    if (keys.send(event)) return true;
    if (state_->focused && event.kind==dock::KeyboardKind::press) {
        dock::SurfaceInput e{dock::InputKind::key};
        e.key=event.key;e.ctrl=event.ctrl;e.shift=event.shift;
        return send(e);
    }
    return false;
}
bool SurfaceSession::send(const dock::SurfaceInput& e) {
    const bool down=e.kind==dock::InputKind::down || e.kind==dock::InputKind::doubleClick;
    if (down) state_->keys.pointerDown(e.spaceDown);
    bool handled=state_->surface.onInput && state_->surface.onInput(e);
    if (!handled && e.kind==dock::InputKind::down && e.button==dock::MouseButton::primary && state_->surface.onPress) {
        state_->surface.onPress(e.x,e.y,e.width,e.height);
        return true;
    }
    if (down && handled && state_->focused) state_->captured=true;
    if (e.kind==dock::InputKind::up || e.kind==dock::InputKind::cancel) state_->captured=false;
    return handled;
}
}
