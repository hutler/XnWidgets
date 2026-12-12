#include "window_x11.hpp"

namespace xn::desktop {
class X11Tiles final : public X11Canvas {
public:
    using X11Canvas::X11Canvas;
    void bind() override {
        for (size_t i=0;i<host.content_.items.size();++i) {
            auto grid=host.content_.items[i].tiles;
            if (!grid || grid->openEditor) continue;
            grid->openEditor=[this,i](ui::detail::TileRect r,const std::wstring& text){return openNameEditor(i,r,text);};
            grid->positionEditor=[this](ui::detail::TileRect r){positionNameEditor(r);};
            grid->closeEditor=[this]{closeNameEditor();};
        }
        if (editingTile_>=0) {
            positionNameEditor(editorRect_);
            if (editingTile_>=0) presentNameEditor(nameEditor_->content_.items.front().text);
        }
    }
    bool editing() const override { return editingTile_>=0; }
    void reposition() override {
        if (editingTile_>=0) positionNameEditor(editorRect_);
    }
    bool editorEvent(XEvent& e) override {
        if (nameEditor_ && nameEditor_->handle==e.xany.window) {
            if (editingTile_>=0) nameEvent(e);
            else if (e.type==SelectionRequest) nameEditor_->event(e);
            return true;
        }
        return false;
    }
    void cancel(int i) override {
        host.content_.items[i].tiles->cancel();
        ungrab();
    }
    void move(const Item& item,const XMotionEvent& e) override {
        item.tiles->move({e.x-item.left,e.y-item.top,e.x_root,e.y_root});
    }
    void press(int pressed_,const XButtonEvent& e) override {
        const auto& item=host.content_.items[pressed_];
        const int x=e.x-item.left,y=e.y-item.top;
        const auto id=item.tiles->hit(x,y);
        const bool twice=id && id==lastTile_ && pressed_==lastTileControl_ && e.time-lastClick_<400 &&
            std::abs(e.x_root-lastClickX_)<=4 && std::abs(e.y_root-lastClickY_)<=4;
        lastClickX_=e.x_root; lastClickY_=e.y_root;
        lastTileControl_=pressed_; lastTile_=twice ? 0 : id; lastClick_=e.time;
        auto grid=item.tiles; // A selection callback can present a new copy of the form content.
        grid->press({x,y,e.x_root,e.y_root},
                          e.state&ControlMask,e.state&ShiftMask,twice);
        if (grid->tracking())
            tileGrab_=XGrabPointer(host.display,host.handle,False,PointerMotionMask|ButtonPressMask|ButtonReleaseMask,
                GrabModeAsync,GrabModeAsync,None,None,e.time)==GrabSuccess;
    }
    void ungrab() override {
        if (tileGrab_) XUngrabPointer(host.display,CurrentTime);
        tileGrab_=false;
    }
    void release(const Item& item,const XButtonEvent& e) override {
        item.tiles->release({e.x-item.left,e.y-item.top,e.x_root,e.y_root});
    }
    void scroll(const Item& item,int delta,bool) override { item.tiles->scroll(delta); }
    void context(const Item& item,ui::TilePointer point) override { item.tiles->context(point); }
    bool menu(int i,const Item& item) override {
        return item.tiles->keyboardContext([&](int x,int y) {
            ::Window ignored{}; int sx=0,sy=0;
            XTranslateCoordinates(host.display,host.handle,DefaultRootWindow(host.display),item.left+x,item.top+y,&sx,&sy,&ignored);
            return ui::MenuPoint{sx,sy};
        });
    }
    void navigate(const Item& item,ui::detail::TileKey key,bool range) override {
        item.tiles->key(key,range);
    }
    void resetClick() override { lastTile_=0; }
private:
    ui::Id lastTile_=0;
    int lastTileControl_=-1;
    bool tileGrab_=false;
    std::unique_ptr<X11Window> nameEditor_;
    int editingTile_=-1;
    ui::detail::TileRect editorRect_{};
    FormRect nameBounds(const Item& item,ui::detail::TileRect r) const {
        return FormRect{item.left+r.x,item.top+r.y,r.w,r.h}.inside(host.clipFor(item));
    }
    void positionNameEditor(ui::detail::TileRect r) {
        editorRect_=r;
        const auto& item=host.content_.items[editingTile_];
        auto box=nameBounds(item,r);
        if (!item.visible || !box.w || !box.h) {item.tiles->cancelRename(); return;}
        XMoveResizeWindow(host.display,nameEditor_->handle,box.x,box.y,box.w,box.h);
        if (!nameEditor_->content_.items.empty()) nameEditor_->content_.items.front().height=r.h;
    }
    void presentNameEditor(const std::string& draft) {
        const auto& tile=host.content_.items[editingTile_];
        Content form;
        form.fontSize=host.content_.fontSize; form.background=tile.background; form.accent=host.content_.accent;
        Item field{};
        field.text=draft; field.editable=true; field.enabled=true; field.height=editorRect_.h;
        field.background=tile.background; field.foreground=tile.foreground; field.border=tile.border;
        form.items.push_back(std::move(field));
        form.root.item=0;
        nameEditor_->present(form);
    }
    bool openNameEditor(size_t i,ui::detail::TileRect r,const std::wstring& draft) {
        XWindowAttributes attr{};
        if (!host.canFocus(static_cast<int>(i)) || !XGetWindowAttributes(host.display,host.handle,&attr) || attr.map_state!=IsViewable) return false;
        if (editingTile_>=0) host.content_.items[editingTile_].tiles->cancelRename();
        if (editingTile_>=0) return false;
        auto box=nameBounds(host.content_.items[i],r);
        if (!box.w || !box.h) return false;
        if (!nameEditor_) {
            auto child=XCreateSimpleWindow(host.display,host.handle,0,0,r.w,r.h,0,0,0);
            nameEditor_=std::make_unique<X11Window>(host.display,child,r.w,r.h);
        }
        host.focus_=editingTile_=static_cast<int>(i);
        positionNameEditor(r);
        const auto bytes=std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(draft);
        presentNameEditor(bytes);
        nameEditor_->cursors_[0]={0,bytes.size()};
        XMapRaised(host.display,nameEditor_->handle);
        nameEditor_->focus(0);
        return true;
    }
    void closeNameEditor() {
        editingTile_=-1;
        nameEditor_->text_->cancelPaste();
        nameEditor_->text_->focus(false);
        ::Window current; int revert;
        XGetInputFocus(host.display,&current,&revert);
        if (current==nameEditor_->handle) {
            XWindowAttributes attr{};
            if (XGetWindowAttributes(host.display,host.handle,&attr) && attr.map_state==IsViewable)
                XSetInputFocus(host.display,host.handle,RevertToParent,CurrentTime);
        }
        XUnmapWindow(host.display,nameEditor_->handle);
    }
    void nameEvent(XEvent& e) {
        auto grid=host.content_.items[editingTile_].tiles;
        if (e.type==FocusOut) {
            ::Window current; int revert;
            XGetInputFocus(host.display,&current,&revert);
            if (current!=nameEditor_->handle) { grid->cancelRename(); return; }
        }
        if (e.type==KeyPress) {
            const auto key=XLookupKeysym(&e.xkey,0);
            if (key==XK_Escape || key==XK_Tab || key==XK_ISO_Left_Tab) { grid->cancelRename(); return; }
            if (key==XK_Return || key==XK_KP_Enter) {
                auto draft=std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(nameEditor_->content_.items.front().text);
                grid->submitRename(draft);
                return;
            }
        }
        nameEditor_->event(e);
    }
};
}

namespace xn::ui::detail {
void enableTiles() {
    desktop::tileCanvas.store([](desktop::X11Window& host) -> std::unique_ptr<desktop::X11Canvas> {
        return std::make_unique<desktop::X11Tiles>(host);
    }, std::memory_order_relaxed);
}
}
