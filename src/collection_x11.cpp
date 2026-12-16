#include "window_x11.hpp"
#include <stdexcept>

namespace xn::desktop {
class X11Rows final : public X11Canvas {
public:
    using X11Canvas::X11Canvas;
    void bind() override {
        for (int i=0;i<int(host.content_.items.size());++i) {
            const auto& peer=host.content_.items[i].collection;
            if (peer) peer->openEditor=[this,i]{ open(i,host.content_.items[i].collection); };
        }
    }
    void cancel(int i) override { host.content_.items[i].collection->cancelPress(); }
    void move(const Item& item,const XMotionEvent& e) override { item.collection->move(e.y-item.top,e.x-item.left); }
    void press(int i,const XButtonEvent& e) override {
        const auto& item=host.content_.items[i];
        const bool twice=lastCollection_==i && e.time-lastClick_<400 &&
            std::abs(e.x_root-lastClickX_)<=4 && std::abs(e.y_root-lastClickY_)<=4;
        lastCollection_=twice ? -1 : i;
        lastClick_=e.time; lastClickX_=e.x_root; lastClickY_=e.y_root;
        auto collection=item.collection;
        collection->press(e.x-item.left,e.y-item.top,twice,e.state&ControlMask,e.state&ShiftMask);
        if (twice && collection->editor.id) open(i,collection);
    }
    void resetClick() override { lastCollection_=-1; }
    void release(const Item& item,const XButtonEvent& e) override {
        item.collection->release(e.x-item.left,e.y-item.top);
    }
    void scroll(const Item& item,int delta,bool horizontal) override {
        item.collection->scroll(horizontal?0:3*delta,horizontal?3*delta:0);
    }
    void context(const Item& item,ui::TilePointer point) override { item.collection->context(point); }
    bool menu(int i,const Item& item) override {
        if (!item.collection->onContext) return false;
        int x,y;
        if (host.menuAnchor(i,x,y)) item.collection->context({0,0,x,y},true);
        return true;
    }
    void navigate(const Item& item,ui::detail::TileKey key,bool range) override { item.collection->key(key,range); }
    ~X11Rows() override {
        for (auto& item:host.content_.items) if (item.collection) item.collection->openEditor=nullptr;
        if (rows_) rows_->syncEditor=nullptr;
    }
    bool editing() const override {return bool(rows_);}
    bool key(const Item& item,KeySym sym,bool shift) override {
        if (sym==XK_Escape && item.collection->cancelPress()) return true;
        if (sym==XK_F2 && item.collection->editCell(item.collection->selectedId(),-1)) {
            open(host.focus_,item.collection);
            return true;
        }
        return X11Canvas::key(item,sym,shift);
    }
    void reposition() override {
        if (!rows_) return;
        auto& item=host.content_.items[index_];
        auto r=rows_->cellBounds();
        auto b=FormRect{item.left+r.x,item.top+r.y,r.w,r.h}.inside(item.rect()).inside(host.clipFor(item));
        if (!rows_->editor.id || !b.w || !b.h || !item.visible || !item.enabled) { close(false);return; }
        if (!rows_->editor.error.empty()) {
            b.w=std::min(item.left+item.width-b.x,std::max(b.w,260));b.h+=r.h;
        }
        XMoveResizeWindow(host.display,child_->handle,b.x,b.y,b.w,b.h);
    }
    void paste(int i,const std::string& text) override {
        auto peer=host.content_.items[i].collection;
        const auto pending=recipient_.lock();
        recipient_.reset();
        if (!peer || peer!=pending || peer->cellSelection.revision!=revision_) return;
        std::wstring value;
        try { value=convert_.from_bytes(text); }
        catch (const std::range_error&) { return; }
        if (convert_.converted()==text.size()) peer->pasteCells(value);
    }
    bool editorEvent(XEvent& e) override {
        if (!rows_ && e.xany.window==host.handle && e.type==KeyPress && host.canFocus(host.focus_) &&
            (e.xkey.state&ControlMask) && !(e.xkey.state&(Mod1Mask|Mod4Mask))) {
            const auto peer=host.content_.items[host.focus_].collection;
            const auto key=XLookupKeysym(&e.xkey,0);
            if (peer && peer->ranges() && (key==XK_c || key==XK_v)) {
                if (!host.text_) host.text_=std::make_unique<TextServices>(host.display,host.handle);
                if (key==XK_c) {
                    if (auto text=peer->copyCells()) host.text_->copy(convert_.to_bytes(*text),e.xkey.time);
                } else {
                    host.text_->cancelPaste();
                    recipient_=peer;
                    revision_=peer->cellSelection.revision;
                    if (auto local=host.text_->paste(host.focus_,e.xkey.time)) paste(host.focus_,*local);
                }
                return true;
            }
        }
        if (!child_) return false;
        if (child_->popupEvent(e)) return true;
        if (e.xany.window!=child_->handle) return false;
        if (!rows_) {
            if (e.type==SelectionRequest) child_->event(e);
            return true;
        }
        if (e.type==FocusOut && e.xfocus.mode==NotifyNormal) {
            ::Window current;int revert;
            XGetInputFocus(host.display,&current,&revert);
            if (current!=child_->handle) {close(false);return true;}
        }
        if (e.type==KeyPress) {
            auto k=XLookupKeysym(&e.xkey,0);
            if (k==XK_Escape) {close(true);return true;}
            bool tab=k==XK_Tab || k==XK_ISO_Left_Tab;
            if (tab || k==XK_Return || k==XK_KP_Enter) {
                auto peer=rows_;
                int index=index_;
                auto value=peer->editor.value;
                if (child_->content_.items.front().editable)
                    value=convert_.from_bytes(child_->content_.items.front().text);
                if (!peer->submitCell(value,tab ? (e.xkey.state&ShiftMask ? -1 : 1) : 0)) {present();return true;}
                if (peer->editor.id) open(index,peer);
                else {
                    close(true);
                    if (tab) {auto next=e;next.xkey.window=host.handle;host.event(next);}
                }
                return true;
            }
        }
        child_->event(e);
        return true;
    }
private:
    std::weak_ptr<ui::detail::CollectionPeer> recipient_;
    size_t revision_=0;
    std::shared_ptr<ui::detail::CollectionPeer> rows_;
    std::unique_ptr<X11Window> child_;
    std::wstring_convert<std::codecvt_utf8<wchar_t>> convert_;
    int index_=-1;
    void close(bool restore) {
        if (!rows_) return;
        rows_->editor.cancel();rows_->syncEditor=nullptr;rows_.reset();
        if (child_->comboPopup_) child_->comboPopup_->close();
        if (restore) host.focus(index_);
        XUnmapWindow(host.display,child_->handle);
    }
    void present() {
        auto& e=rows_->editor;
        auto& item=host.content_.items[index_];
        Content form;
        form.fontSize=host.content_.fontSize;form.background=item.background;form.accent=host.content_.accent;
        Item field{};
        int h=rows_->cellBounds().h;
        field.height=h;field.enabled=true;field.editable=true;field.text=convert_.to_bytes(e.value);
        field.surface=field.background=item.background;field.foreground=item.foreground;
        field.selection=item.selection;field.onSelection=item.onSelection;field.border=item.border;
        field.tooltip=convert_.to_bytes(e.cell.tooltip);
        if (e.cell.kind==ui::CellKind::choice) {
            field.editable=false;field.combo=ComboState{{},-1};
            for (auto& s:e.cell.options) {
                if (s==e.value) field.combo->index=int(field.combo->options.size());
                field.combo->options.push_back(convert_.to_bytes(s));
            }
        } else if (e.cell.kind==ui::CellKind::check) {
            field.editable=false;field.button=field.checkbox=true;field.text.clear();field.selected=e.value==L"1";
        }
        form.items.push_back(std::move(field));
        form.root.children.push_back({{},0,0,false,false,0,h});
        if (!e.error.empty()) {
            form.items.push_back({convert_.to_bytes(e.error),false,true,0,h,0x842222,0xffffff,0});
            form.root.children.push_back({{},1,0,false,false,0,h});
        }
        child_->present(form);
        reposition();
    }
    void open(int i,std::shared_ptr<ui::detail::CollectionPeer> peer) {
        if (rows_ && rows_!=peer) close(false);
        rows_=std::move(peer);index_=i;
        if (!child_) {
            auto w=XCreateSimpleWindow(host.display,host.handle,0,0,1,1,0,0,0);
            child_=std::make_unique<X11Window>(host.display,w,1,1);
            child_->choose=[this](int,int n) {
                auto& e=rows_->editor;e.value=e.cell.options.at(n);present();
            };
            child_->activate=[this](int) {
                auto& e=rows_->editor;e.value=e.value==L"1" ? L"0" : L"1";present();
            };
        }
        rows_->syncEditor=[this]{reposition();};
        present();
        if (!rows_) return;
        child_->cursors_[0]={0,child_->content_.items[0].text.size()};
        XMapRaised(host.display,child_->handle);
        child_->focus(0);
    }
    int lastCollection_=-1;
};
}

namespace xn::ui::detail {
void enableCollections() {
    desktop::rowCanvas.store([](desktop::X11Window& host) -> std::unique_ptr<desktop::X11Canvas> {
        return std::make_unique<desktop::X11Rows>(host);
    }, std::memory_order_relaxed);
    collectionFactory.store(mountCollection, std::memory_order_relaxed);
}
}
