#include "form_desktop.hpp"
#include "tile_peer.hpp"
#include "collection_peer.hpp"
#include "number_step.hpp"
#include "color_picker_desktop.hpp"
#include <algorithm>
#include <cmath>
#include <codecvt>
#include <cstdio>
#include <locale>
#include <map>
#include <type_traits>

namespace xn::ui {
namespace {
using WideCodec=std::conditional_t<sizeof(wchar_t)==2,std::codecvt_utf8_utf16<wchar_t>,std::codecvt_utf8<wchar_t>>;
std::string utf8(const std::wstring& text) {
    return std::wstring_convert<WideCodec>{}.to_bytes(text);
}

bool editable(Type t) { return t == Type::textField || t == Type::numberField || t == Type::multiline; }
bool container(Type t) { return t==Type::row || t==Type::column || t==Type::toolbar || t==Type::grid || t==Type::flow || t==Type::frame; }
bool checkable(Type t) { return t==Type::toggleButton || t==Type::checkBox || t==Type::radioButton || t==Type::section; }
const Widget* dialogButton(const Widget& w,ButtonRole role) {
    if (!w.enabled || (w.type==Type::section && !w.checked)) return nullptr;
    if (w.type==Type::button && w.role==role) return &w;
    for (size_t i=0;i<w.children.size();++i) {
        if (w.type==Type::tabs && int(i)!=w.selectedIndex) continue;
        if (auto* button=dialogButton(w.children[i],role)) return button;
    }
    return nullptr;
}
int rowHeight(const Widget& w) {
    if (w.type==Type::section) return 32+(w.checked ? 6+rowHeight(w.children.front()) : 0);
    if (w.type==Type::frame) {
        const auto& b=w.box;
        int h=rowHeight(w.children.front())+2*std::max(0,b.padding);
        return std::max(b.minHeight,b.maxHeight>0 ? std::min(h,b.maxHeight) : h);
    }
    if (w.type==Type::grid) {
        int h=0, row=0;
        for (size_t i=0;i<w.children.size();++i) {
            row=std::max(row,rowHeight(w.children[i]));
            if ((i+1)%std::max(1,w.columns)==0 || i+1==w.children.size()) {h+=row+(i+1<w.children.size()?w.gap:0); row=0;}
        }
        return h;
    }
    if (w.type==Type::splitter) {
        const int a=rowHeight(w.children[0]),b=rowHeight(w.children[1]);
        return w.splitAxis==Axis::horizontal ? std::max(a,b) : std::max(a,w.split.minFirst)+splitterThickness+std::max(b,w.split.minSecond);
    }
    if (w.type==Type::groupBox) return 36+rowHeight(w.children.front());
    if (w.type==Type::scrollArea) return std::min(std::max(1,w.minViewportHeight),rowHeight(w.children.front()));
    if (w.type==Type::tabs) {
        int height=0;
        for (auto& page:w.children) height=std::max(height,rowHeight(page));
        return w.children.empty()?0:32+height;
    }
    if (w.type==Type::colorPicker) return detail::DesktopColorPicker::naturalHeight;
    if (w.type==Type::space) return 0;
    if (container(w.type)) {
        int height=0;
        for (const auto& child : w.children)
            height=w.type==Type::column ? height+rowHeight(child) : std::max(height,rowHeight(child));
        if (w.type==Type::column && !w.children.empty()) height+=std::max(0,w.gap)*(int(w.children.size())-1);
        return height;
    }
    if (detail::isDesktopCollection(w.type)) return w.type==Type::table ? 126 : 100;
    if (w.type==Type::tiles) return std::max(1,w.minViewportHeight);
    return w.type==Type::label ? 24 : w.type==Type::multiline ? 96 : 32;
}

#ifdef XN_TEST_HOST
int runForm(Form,desktop::Window*) { return 0; }
#else
int runForm(Form form,desktop::Window* owner);
#endif
class BasicView final : public FormView {
public:
    BasicView(Form f, desktop::Window& window) : form(std::move(f)), host(window) {
        collect(form.content);
    }
    void start(bool standalone) {
        host.onFiles=form.onFiles;
        host.activate = [this](int i) {
            if (i < 0 || static_cast<size_t>(i) >= controls.size()) return;
            auto& w = *controls[i];
            if (w.type==Type::numberField && w.numberRange) {
                int part=partIndex(i);
                if (part) stepNumber(i-part,part==2);
            }
            else if (w.type==Type::tabs) selectPage(w,partIndex(i),true);
            else if (w.enabled && checkable(w.type)) {
                if (w.type==Type::radioButton) {
                    int first=i,last=i;
                    while (first>0 && !controls[first]->startsGroup && controls[first-1]->type==Type::radioButton) --first;
                    while (last+1<int(controls.size()) && controls[last+1]->type==Type::radioButton && !controls[last+1]->startsGroup) ++last;
                    for (int j=first;j<=last;++j) controls[j]->checked=(j==i);
                    refresh();
                } else setChecked(w.id,!w.checked);
                if (form.onChange) form.onChange(*this,w.id);
            }
            else if (w.enabled && w.type == Type::button && form.onAction) form.onAction(*this, w.id);
        };
        host.stepTab=[this](int i,int delta) {
            auto& w=*controls.at(i);
            if (w.type==Type::tabs) selectPage(w,std::clamp(partIndex(i)+delta,0,int(w.children.size())-1),true);
        };
        host.appearanceChanged=[this] { if (form.theme.mode==ThemeMode::system) refresh(); };
        host.choose=[this](int i,int index) {
            auto& w=*controls.at(i);
            if (w.enabled && w.type==Type::comboBox && index>=0 && size_t(index)<w.options.size())
                selectOption(w,index,true);
        };
        host.divide=[this](int i,double value) {
            auto& w=*controls.at(i);
            if (!w.enabled || w.type!=Type::splitter || w.split.ratio==value) return;
            w.split.ratio=normalizedRatio(value); refresh();
            if (w.id && form.onChange) form.onChange(*this,w.id);
        };
        host.slide=[this](int i,int value) {
            auto& w=*controls.at(i);
            if (!w.enabled) return;
            if (w.type==Type::colorPicker) {
                if (auto rgb=detail::DesktopColorPicker::moveChannel(w.color,partIndex(i),value)) {
                    colorDrafts.erase(&w);
                    commitColor(w,*rgb);
                }
                return;
            }
            if (w.type!=Type::slider) return;
            value=std::clamp(value,w.sliderMin,w.sliderMax);
            if (value==w.sliderPosition) return;
            w.sliderPosition=value;
            refresh();
            if (form.onChange) form.onChange(*this,w.id);
        };
        host.stepEditor=[this](int i,int direction) {
            auto& field=*controls.at(i);
            if (field.type==Type::textField && form.onTextNavigate)
                form.onTextNavigate(*this,field.id,direction);
            else stepNumber(i,direction<0);
        };
        host.edited = [this](int i, const std::string& value) {
            auto& w = *controls.at(i);
            if (w.type==Type::colorPicker) {
                if (w.enabled && partIndex(i)==detail::DesktopColorPicker::hexPart) {
                    colorDrafts[&w]=value;
                    if (auto rgb=detail::DesktopColorPicker::parse(value)) commitColor(w,*rgb);
                }
                return;
            }
            auto text = std::wstring_convert<WideCodec>{}.from_bytes(value);
            if (w.text == text) return;
            w.text = std::move(text);
            if (w.numberRange) refresh();
            if (form.onChange) form.onChange(*this, w.id);
        };
        host.editFinished=[this](int i) {
            if (i>=0 && size_t(i)<controls.size() && colorDrafts.erase(controls[i])) refresh();
        };
        host.command=[this](Id id) {
            if (auto* control=find(id); control && !control->enabled) return;
            if (form.onAction) form.onAction(*this,id);
        };
        host.dialogKey=[this,standalone](ButtonRole role) {
            if (auto* w=dialogButton(form.content,role)) {
                if (form.onAction) form.onAction(*this,w->id);
                return true;
            }
            if (standalone && role==ButtonRole::cancel) { close(); return true; }
            return false;
        };
        fitInitialHeight=standalone && form.height<=0;
        if (standalone) { host.topmost(form.topmost); host.setMenus(form.menus); }
        refresh();
        if (!standalone) return;
        for (size_t i = 0; i < controls.size(); ++i)
            if (((controls[i]->type==Type::colorPicker && partIndex(i)==detail::DesktopColorPicker::hexPart) || controls[i]->type == Type::button || controls[i]->type==Type::comboBox || controls[i]->type==Type::slider || checkable(controls[i]->type) || controls[i]->type==Type::splitter || detail::isDesktopCollection(controls[i]->type) || controls[i]->type==Type::tiles || editable(controls[i]->type) ||
                 (controls[i]->type==Type::tabs && partIndex(i)==controls[i]->selectedIndex)) && controls[i]->enabled) {
                host.focus(static_cast<int>(i)); break;
            }
    }
    std::optional<MenuPoint> menuAnchor(Id id) const override {
        auto* widget=find(id);
        auto it=std::find(controls.begin(),controls.end(),widget);
        MenuPoint point{};
        if (!widget || it==controls.end() || !host.menuAnchor(int(it-controls.begin()),point.x,point.y)) return {};
        return point;
    }
    TileView* tiles(Id id) override {
        auto it=grids.find(id);
        return it==grids.end() ? nullptr : it->second.get();
    }
    std::wstring text(Id id) const override {
        auto* w = find(id);
        return w ? w->text : L"";
    }
    void setText(Id id, const std::wstring& value) override {
        auto* w = find(id);
        if (w && w->text != value && setTextSilently(id,value) && editable(w->type) && form.onChange)
            form.onChange(*this,id);
    }
    bool setTextSilently(Id id, const std::wstring& value) override {
        auto* w = find(id);
        if (!w) return false;
        if (w->text != value) { w->text = value; refresh(); }
        return true;
    }
    void setEnabled(Id id, bool value) override {
        if (auto* w = find(id)) { w->enabled = value; if (!value) colorDrafts.erase(w); refresh(); }
    }
    void focus(Id id) override {
        if (!id) return;
        bool changed=false;
        auto* target=locate(form.content,id,&changed);
        if (changed) refresh();
        focusWidget(target);
    }
    std::optional<int> sliderValue(Id id) const override {
        auto* w=find(id);
        return w && w->type==Type::slider ? std::optional<int>(w->sliderPosition) : std::nullopt;
    }
    void setSliderValue(Id id,int value) override {
        auto* w=find(id);
        if (!w || w->type!=Type::slider) return;
        value=std::clamp(value,w->sliderMin,w->sliderMax);
        if (value!=w->sliderPosition) { w->sliderPosition=value; refresh(); }
    }
    int selectedIndex(Id id) const override {
        if (auto* c=collection(id)) return c->selected();
        auto* w=find(id);
        return w && (w->type==Type::tabs || w->type==Type::comboBox) ? w->selectedIndex : -1;
    }
    void setSelectedIndex(Id id,int index) override {
        if (auto* c=collection(id)) { c->select(index); return; }
        auto* w=find(id);
        if (!w) return;
        if (w->type==Type::tabs) selectPage(*w,index,false);
        if (w->type==Type::comboBox) selectOption(*w,index,false);
    }
    TreeView* tree(Id id) override {
        auto* c=collection(id,Type::tree);
        return c && find(id)->treeOptions ? c : nullptr;
    }
    bool setTreeNodes(Id id,std::vector<TreeNode> nodes) override {
        auto* c=collection(id,Type::tree); return c && c->setNodes(std::move(nodes));
    }
    bool setTreeText(Id id,Id key,std::wstring text) override {
        auto* c=collection(id,Type::tree); return c && c->setLabel(key,std::move(text));
    }
    Id selectedTreeId(Id id) const override {
        auto* c=collection(id,Type::tree); return c ? c->selectedId() : 0;
    }
    bool setSelectedTreeId(Id id,Id key) override {
        auto* c=collection(id,Type::tree); return c && c->selectId(key);
    }
    std::optional<TreeViewport> treeViewport(Id id) const override {
        auto* c=collection(id,Type::tree); return c ? c->viewport() : std::nullopt;
    }
    bool setTreeViewport(Id id,const TreeViewport& viewport) override {
        auto* c=collection(id,Type::tree); return c && c->restore(viewport);
    }
    bool setTableRows(Id id,TableRows rows) override {
        auto* c=collection(id,Type::table); return c && c->setRows(std::move(rows));
    }
    bool refreshTableRow(Id id,Id key) override {
        auto* c=collection(id,Type::table); return c && c->refreshRow(key);
    }
    Id selectedTableRowId(Id id) const override {
        auto* c=collection(id,Type::table); return c ? c->selectedId() : 0;
    }
    bool setSelectedTableRowId(Id id,Id key) override {
        auto* c=collection(id,Type::table); return c && c->selectId(key);
    }
    std::optional<double> splitRatio(Id id) const override {
        auto* w=find(id);
        return w && w->type==Type::splitter ? std::optional<double>(w->split.ratio) : std::nullopt;
    }
    void setSplitRatio(Id id,double value) override {
        auto* w=find(id);
        if (!w || w->type!=Type::splitter) return;
        value=normalizedRatio(value);
        if (w->split.ratio!=value) {
            w->split.ratio=value; refresh();
            if (form.onChange) form.onChange(*this,id);
        }
    }
    void setTitle(const std::wstring& title) override { host.setTitle(utf8(title)); }
    void setTopmost(bool value) override { host.topmost(value); }
    void setScale(double percent) override {
        if (std::isfinite(percent) && percent > 0) { form.scale = percent; refresh(); }
    }
    void setTheme(const Theme& theme) override { form.theme = theme; refresh(); }
    void setStyle(Id id, std::shared_ptr<const ControlStyle> style) override {
        if (auto* w = find(id)) { w->style = std::move(style); refresh(); }
    }
    bool checked(Id id) const override { auto* w=find(id); return w && checkable(w->type) && w->checked; }
    CheckState checkState(Id id) const override {
        auto* w=find(id);
        if (w && w->type==Type::checkBox && w->mixed) return CheckState::mixed;
        return FormView::checkState(id);
    }
    void setCheckState(Id id,CheckState state) override {
        if (state!=CheckState::mixed) return setChecked(id,state==CheckState::checked);
        auto* w=find(id);
        if (!w || w->type!=Type::checkBox || w->mixed) return;
        w->checked=false; w->mixed=true; refresh();
    }
    void setChecked(Id id,bool checked) override {
        auto* w=find(id);
        if (!w || !checkable(w->type) || w->type==Type::radioButton || (w->checked==checked && !w->mixed)) return;
        w->mixed=false;
        int focused=host.focusedItem();
        const bool rescue=w->type==Type::section && !checked && focused>=0 && controls.at(focused)->id &&
            locate(w->children.front(),controls[focused]->id)==controls[focused];
        w->checked=checked; refresh();
        if (rescue) focusWidget(w);
    }
    int progressValue(Id id) const override {
        auto* w=find(id);
        return w && w->type==Type::progress ? w->sliderPosition : -1;
    }
    void setProgressValue(Id id,int value) override {
        auto* w=find(id);
        if (!w || w->type!=Type::progress) return;
        value=std::clamp(value,0,100);
        if (w->sliderPosition!=value) {w->sliderPosition=value; refresh();}
    }
    std::optional<Color> colorValue(Id id) const override {
        auto* w=find(id);
        return w && w->type==Type::colorPicker ? std::optional<Color>(w->color) : std::nullopt;
    }
    void setColorValue(Id id,Color value) override {
        if (auto* w=find(id); w && w->type==Type::colorPicker) {
            w->color=value & 0xffffff;
            colorDrafts.erase(w);
            refresh();
        }
    }
    int showDialog(Form child) override {
        const int focus=host.focusedItem();
        const int code=runForm(std::move(child),&host);
        if (focus>=0) host.focus(focus);
        return code;
    }
    std::optional<Color> chooseColor(Color initial) override {
        constexpr Id field=1,accept=2,cancel=3;
        Form picker;
        picker.title=L"Color"; picker.theme=form.theme; picker.scale=form.scale;
        picker.content=column({colorPicker(field,L"RGB",initial),row({space(),
            button(cancel,L"Cancel",ButtonRole::cancel),button(accept,L"OK",ButtonRole::accept)})});
        std::optional<Color> value;
        picker.onAction=[&](FormView& child,Id id) {
            if (id==accept) value=child.colorValue(field);
            child.closeWithResult(id==accept ? 1 : 0);
        };
        return showDialog(std::move(picker))==1 ? value : std::nullopt;
    }
    void close() override { if (host.closePanel) host.closePanel(); else host.close(); }
    void closeWithResult(int code) override { result = code; close(); }
    int result = 0;
private:
    Form form;
    bool fitInitialHeight=false;
    desktop::Window& host;
    std::vector<Widget*> controls;
    std::map<Id,std::shared_ptr<detail::TilePeer>> grids;
    std::map<Id,std::shared_ptr<detail::CollectionPeer>> collections;
    detail::CollectionPeer* collection(Id id,std::optional<Type> type={}) const {
        auto it=collections.find(id);
        return it!=collections.end() && (!type || find(id)->type==*type) ? it->second.get() : nullptr;
    }
    std::map<const Widget*,std::string> colorDrafts;
    void commitColor(Widget& w,Color rgb) {
        const bool changed=w.color!=rgb;
        w.color=rgb;
        refresh();
        if (changed && form.onChange) form.onChange(*this,w.id);
    }
    void stepNumber(int editor,bool increase) {
        auto& w=*controls.at(editor);
        if (!w.enabled || !w.numberRange) return;
        if (auto text=steppedNumberText(w.text,*w.numberRange,increase)) {
            w.text=std::move(*text);
            refresh();
            host.focusTextEnd(editor);
            if (form.onChange) form.onChange(*this,w.id);
        }
    }
    void collect(Widget& w) {
        if (w.type==Type::splitter) w.split.ratio=normalizedRatio(w.split.ratio);
        if (w.type==Type::section || w.type==Type::groupBox || w.type==Type::splitter) controls.push_back(&w);
        if (w.type==Type::tabs) controls.insert(controls.end(),w.children.size(),&w);
        if (container(w.type) || w.type==Type::section || w.type==Type::splitter || w.type==Type::groupBox || w.type==Type::tabs || w.type==Type::scrollArea) {
            for (auto& child : w.children) collect(child);
        } else if (w.type!=Type::space) {
            controls.push_back(&w);
            if (w.type==Type::colorPicker) controls.insert(controls.end(),detail::DesktopColorPicker::partCount-1,&w);
            if (w.type==Type::numberField && w.numberRange) controls.insert(controls.end(),2,&w);
            if (detail::isDesktopCollection(w.type)) {
#ifdef XN_TEST_HOST
                auto c=detail::mountCollection();
#else
                auto c=detail::collectionFactory.load(std::memory_order_relaxed)();
#endif
                c->initialize(w);
                c->cellSelection.owner=this;
                w.nodes.reset(); w.table.reset(); w.options.clear();
                c->changed=[this,id=w.id]{ if (form.onChange) form.onChange(*this,id); };
                c->activated=[this,id=w.id]{ if (form.onAction) form.onAction(*this,id); };
                c->invalidate=[this,i=int(controls.size()-1)]{host.redrawItem(i);};
                collections.emplace(w.id,std::move(c));
                return;
            }
            if (w.type!=Type::tiles) return;
#ifdef XN_TEST_HOST
            auto grid=detail::mountTiles(w);
#else
            auto grid=detail::tileFactory.load(std::memory_order_relaxed)(w);
#endif
            grid->changed=[this,id=w.id]{ if (form.onChange) form.onChange(*this,id); };
            grid->activated=[this,id=w.id]{ if (form.onAction) form.onAction(*this,id); };
            grid->invalidate=[this,i=static_cast<int>(controls.size()-1)]{ host.redrawItem(i); };
            w.tileItems.reset();
            grids.emplace(w.id,std::move(grid));
        }
    }
    template<class W>
    static W* locate(W& w,Id id,bool* reveal=nullptr) {
        if (w.id==id) return &w;
        for (size_t i=0;i<w.children.size();++i) if (auto* hit=locate(w.children[i],id,reveal)) {
            if constexpr (!std::is_const_v<W>) {
                if (reveal && w.type==Type::section && !w.checked) {w.checked=true; *reveal=true;}
                if (reveal && w.type==Type::tabs && w.selectedIndex!=int(i)) {w.selectedIndex=int(i); *reveal=true;}
            }
            return hit;
        }
        return nullptr;
    }
    Widget* find(Id id) { return id?locate(form.content,id):nullptr; }
    const Widget* find(Id id) const { return id?locate(form.content,id):nullptr; }
    int partIndex(size_t i) const {
        size_t first=i;
        while (first && controls[first-1]==controls[i]) --first;
        return int(i-first);
    }
    void focusWidget(Widget* target) {
        for (size_t i=0;i<controls.size();++i) if (controls[i]==target &&
            (target->type!=Type::colorPicker || partIndex(i)==detail::DesktopColorPicker::hexPart) &&
            (target->type!=Type::tabs || partIndex(i)==target->selectedIndex)) {host.focus(int(i)); return;}
    }
    void selectOption(Widget& w,int index,bool user) {
        if (index<0 || size_t(index)>=w.options.size()) index=-1;
        if (index==w.selectedIndex) return;
        w.selectedIndex=index;
        refresh();
        if (user && form.onChange) form.onChange(*this,w.id);
    }
    void selectPage(Widget& w,int index,bool user) {
        if (index<0 || size_t(index)>=w.children.size()) return;
        if (index==w.selectedIndex) {if (user) refresh(); return;}
        const int focus=host.focusedItem();
        bool restore=false;
        if (focus>=0 && w.selectedIndex>=0) {
            auto* old=controls.at(focus);
            restore=old==&w || (old->id && locate(w.children[w.selectedIndex],old->id)==old);
            if (restore) colorDrafts.erase(old);
        }
        w.selectedIndex=index;
        refresh();
        if (user || restore) focusWidget(&w);
        if (user && w.id && form.onChange) form.onChange(*this,w.id);
    }
    void refresh() {
        const auto& theme = form.theme;
        const bool dark = theme.mode==ThemeMode::system ? host.systemDark() : theme.mode==ThemeMode::dark;
        const auto& p = dark ? theme.dark : theme.light;
        auto px = [&](int n) { return std::max(0, static_cast<int>(std::lround(n * form.scale / 100))); };
        desktop::Content content;
        content.fitInitialHeight=fitInitialHeight;
        fitInitialHeight=false;
        if (theme.mode!=ThemeMode::system) content.darkAppearance=dark;
        content.artwork = theme.artwork;
        content.scale = form.scale / 100;
        content.padding = px(form.padding);
        content.fontSize = std::max(1, px(14));
        content.background = p.background;
        content.accent = p.accent;
        auto append = [&](auto& self, const Widget& w, bool tool,bool enabled) -> desktop::FormNode {
            desktop::FormNode node;
            node.grow=w.grow;
            enabled=enabled && w.enabled;
            if (w.type==Type::splitter) {
                node.kind=desktop::FormNode::split; node.horizontal=w.splitAxis==Axis::horizontal;
                node.gap=px(splitterThickness); node.minFirst=px(w.split.minFirst); node.minSecond=px(w.split.minSecond);
                node.item=int(content.items.size());
                content.items.push_back({"",false,enabled,0,0,p.background,p.accent,p.border});
                content.items.back().divider=desktop::DividerState{node.horizontal,normalizedRatio(w.split.ratio)};
                for (auto& child:w.children) node.children.push_back(self(self,child,false,enabled));
                return node;
            }
            if (w.type==Type::tabs) {
                node.kind=desktop::FormNode::pages; node.selected=w.selectedIndex;
                desktop::FormNode bar;
                bar.horizontal=true; bar.gap=px(2);
                for (size_t i=0;i<w.options.size();++i) {
                    desktop::FormNode header;
                    header.item=int(content.items.size()); header.naturalHeight=px(32);
                    bool selected=int(i)==w.selectedIndex;
                    content.items.push_back({utf8(w.options[i]),true,enabled,0,header.naturalHeight,
                        selected?p.selection:p.surface,selected?p.onSelection:p.text,selected?p.accent:p.border});
                    auto& item=content.items.back(); item.tab=true; item.selected=selected;
                    if (i<w.tabIcons.size() && w.tabIcons[i]) {item.icon=w.tabIcons[i];item.iconSize=px(16);}
                    bar.children.push_back(std::move(header));
                }
                node.children.push_back(std::move(bar));
                for (auto& page:w.children) node.children.push_back(self(self,page,false,enabled));
                return node;
            }
            if (w.type==Type::scrollArea) {
                node.kind=desktop::FormNode::scroll; node.port=int(content.ports.size());
                node.header=px(std::max(1,w.minViewportHeight)); node.inset=px(16);
                content.ports.emplace_back();
                node.children.push_back(self(self,w.children.front(),false,enabled));
                return node;
            }
            if (w.type==Type::frame || w.type==Type::grid || w.type==Type::flow) {
                node.kind=w.type==Type::frame ? desktop::FormNode::frame : desktop::FormNode::tilesLayout;
                node.columns=w.type==Type::grid ? std::max(1,w.columns) : 0;
                node.gap=px(w.gap);
                const auto& b=w.box;
                node.box={px(b.padding),px(b.minWidth),px(b.minHeight),px(b.maxWidth),px(b.maxHeight),b.horizontal,b.vertical};
                for (auto& child:w.children) node.children.push_back(self(self,child,false,enabled));
                return node;
            }
            if (container(w.type)) {
                node.horizontal=w.type!=Type::column;
                node.gap=px(w.gap);
                for (const auto& child : w.children) node.children.push_back(self(self,child,w.type==Type::toolbar,enabled));
                return node;
            }
            if (w.type==Type::space) return node;
            const auto rule = theme.controls.find(w.type);
            ControlState state;
            state.disabled = !enabled;
            auto colors = controlPaint(p, w.type, rule == theme.controls.end() ? nullptr : &rule->second,
                                       w.style.get(), state);
            if (w.type==Type::colorPicker) {
                const auto draft=colorDrafts.find(&w);
                const auto hex=draft==colorDrafts.end() ? utf8(formatColor(w.color)) : draft->second;
                auto picker=detail::DesktopColorPicker::layout(content,utf8(w.text),hex,w.color,enabled,p,colors,px);
                picker.grow=w.grow;
                return picker;
            }
            bool button = w.type==Type::button || checkable(w.type);
            int h = std::max(1, px(rowHeight(w)));
            node.item=static_cast<int>(content.items.size());
            node.naturalHeight=h;
            if (w.type==Type::slider) node.naturalWidth=px(96);
            else if (button) node.naturalWidth=tool ? h : px(88);
            else if (editable(w.type)) node.naturalWidth=px(w.type==Type::multiline ? 100 : 92);
            else if (w.type==Type::tiles) node.naturalWidth=px(80);
            content.items.push_back({utf8(w.text), button, enabled, 0, h, colors.background,
                                     colors.text, colors.border});
            auto& item = content.items.back();
            if (w.type==Type::comboBox) {
                item.combo.emplace();
                for (const auto& option : w.options) item.combo->options.push_back(utf8(option));
                item.combo->index=w.selectedIndex;
                if (w.selectedIndex>=0 && size_t(w.selectedIndex)<w.options.size())
                    item.text=item.combo->options[w.selectedIndex];
                node.naturalWidth=px(64);
                item.surface=p.raised; item.selection=p.selection; item.onSelection=p.onSelection;
            }
            if (w.type==Type::section) {
                node.kind=desktop::FormNode::section; node.header=px(32); node.gap=px(6);
                item.selected=w.checked; item.text=(w.checked ? "▾ " : "▸ ")+item.text;
                node.children.push_back(self(self,w.children.front(),false,enabled));
                return node;
            }
            if (w.type==Type::progress) {
                item.progress=w.sliderPosition; item.selection=colors.accent; node.naturalWidth=px(96);
            }
            if (w.type==Type::checkBox || w.type==Type::radioButton) {
                item.checkbox=w.type==Type::checkBox; item.radio=!item.checkbox; item.selected=w.checked;
                item.mixed=item.checkbox && w.mixed;
            }
            if (w.type==Type::toggleButton) {
                item.toggle=true; item.selected=w.checked;
                if (w.checked) {item.background=p.selection; item.foreground=p.onSelection; item.border=p.accent;}
            }
            if (w.type==Type::groupBox) {
                node.kind=desktop::FormNode::group; node.inset=px(8); node.header=px(28);
                item.group=true;
                node.children.push_back(self(self,w.children.front(),false,enabled));
                return node;
            }
            if (detail::isDesktopCollection(w.type) || w.type==Type::tiles) {
                if (w.type==Type::tiles) item.tiles=grids.at(w.id);
                else {item.collection=collections.at(w.id); node.naturalWidth=px(120);}
                item.surface=p.surface; item.selection=p.selection; item.onSelection=p.onSelection; item.muted=p.muted;
            }
            item.editable = editable(w.type);
            item.navigateText = w.type==Type::textField && form.onTextNavigate;
            item.clearOnEscape = w.type==Type::textField && w.clearOnEscape;
            if (w.type==Type::slider) {
                item.slider=desktop::SliderState{w.sliderMin,w.sliderMax,w.sliderPosition};
                item.selection=colors.accent;
            }
            item.multiline = w.type == Type::multiline;
            item.maxLength = w.maxLength;
            item.iconOnly = w.showsIconOnly();
            if (w.icon && w.icon->rasterFor(1)) item.icon = w.icon;
            item.iconSize = std::max(1, px(18));
            item.tooltip = utf8(w.tooltip);
            if (w.shortcut.key > 0 && w.shortcut.key < 128) item.shortcut = static_cast<char>(w.shortcut.key);
            if (w.type==Type::numberField && w.numberRange) {
                item.steppable=true;
                desktop::FormNode row;
                row.horizontal=true; row.grow=w.grow; node.grow=true;
                node.naturalWidth=px(60);
                row.children.push_back(node);
                const auto value=parseNumber(w.text);
                for (int direction : {-1,1}) {
                    desktop::FormNode part;
                    part.item=int(content.items.size()); part.naturalHeight=h; part.naturalWidth=px(25);
                    const bool available=enabled && value &&
                        (direction>0 ? *value<w.numberRange->maximum : *value>w.numberRange->minimum);
                    content.items.push_back({direction>0 ? "+" : "−",true,available,0,h,p.raised,
                        available ? p.text : p.muted,p.border});
                    content.items.back().stepButton=true;
                    row.children.push_back(part);
                }
                return row;
            }
            item.contextMenu = w.contextMenu;
            item.role = w.role;
            item.ctrl = w.shortcut.ctrl;
            item.alt = w.shortcut.alt;
            item.shift = w.shortcut.shift;
            return node;
        };
        content.root=append(append,form.content,false,true);
        for (size_t i=0;i<controls.size();++i) content.items.at(i).id=controls[i]->id;
        host.present(content);
    }
};
#ifdef XN_TEST_HOST
}
std::unique_ptr<FormView> mountTestForm(Form form,desktop::Window& window) {
    auto view=std::make_unique<BasicView>(std::move(form),window);
    view->start(true);
    return view;
}
#else
bool supported(const Widget& w) {
    if (detail::isDesktopCollection(w.type)) {
        auto mount=detail::collectionFactory.load(std::memory_order_relaxed);
        return w.id>0 && mount && mount()->initialize(w);
    }
    if (w.type==Type::numberField && w.numberRange) {
        const auto& r=*w.numberRange;
        return std::isfinite(r.minimum) && std::isfinite(r.maximum) && std::isfinite(r.step) && r.minimum<=r.maximum && r.step>0;
    }
    if (w.type==Type::slider) return w.sliderMin<=w.sliderPosition && w.sliderPosition<=w.sliderMax;
    if (w.type==Type::splitter) return w.children.size()==2 && std::all_of(w.children.begin(),w.children.end(),supported);
    if (w.type==Type::tabs) return w.options.size()==w.children.size() && std::all_of(w.children.begin(),w.children.end(),supported);
    if (w.type==Type::frame || w.type==Type::section || w.type==Type::groupBox || w.type==Type::scrollArea) return w.children.size()==1 && supported(w.children.front());
    if (w.type==Type::toolbar) return std::all_of(w.children.begin(),w.children.end(),
        [](const Widget& button){return button.type==Type::button;});
    if (container(w.type)) return std::all_of(w.children.begin(),w.children.end(),supported);
    return checkable(w.type) || w.type==Type::progress || w.type==Type::colorPicker || w.type==Type::comboBox || w.type==Type::space || w.type==Type::label || w.type==Type::button || w.type==Type::toggleButton || editable(w.type) ||
           (w.type==Type::tiles && w.id>0 && detail::tileFactory.load(std::memory_order_relaxed));
}
}

bool supportsDesktopForm(const Form& form) {
    return form.menus.empty() && std::isfinite(form.scale) && form.scale>0 && supported(form.content);
}

std::unique_ptr<FormView> mountDesktopForm(Form form, desktop::Window& window) {
    auto view = std::make_unique<BasicView>(std::move(form),window);
    view->start(false);
    return view;
}

namespace {
int runForm(Form form,desktop::Window* owner) {
    if (!std::isfinite(form.scale) || form.scale<=0 || !supported(form.content)) {
        std::fputs("XnWidgets: unsupported desktop form or scale.\n", stderr);
        return 1;
    }
    int height = form.height;
    if (height <= 0) height=2*std::max(0,form.padding)+rowHeight(form.content);
    std::unique_ptr<BasicView> view;
    auto scaled = [&](int n) { return std::max(1, static_cast<int>(std::lround(n * form.scale / 100))); };
    auto status = desktop::open(utf8(form.title), scaled(form.width), scaled(height), [&](desktop::Window& host) {
        view = std::make_unique<BasicView>(std::move(form), host);
        view->start(true);
    },owner,form.popupAt);
    return status || !view ? 1 : view->result;
}

}
int run(Form form) { return runForm(std::move(form),nullptr); }
int FormView::showDialog(Form form) { return run(std::move(form)); }
#endif
}
