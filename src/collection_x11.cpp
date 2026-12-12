#include "window_x11.hpp"

namespace xn::desktop {
class X11Rows final : public X11Canvas {
public:
    using X11Canvas::X11Canvas;
    void move(const Item& item,const XMotionEvent& e) override { item.collection->move(e.y-item.top); }
    void press(int i,const XButtonEvent& e) override {
        const auto& item=host.content_.items[i];
        const bool twice=lastCollection_==i && e.time-lastClick_<400 &&
            std::abs(e.x_root-lastClickX_)<=4 && std::abs(e.y_root-lastClickY_)<=4;
        lastCollection_=twice ? -1 : i;
        lastClick_=e.time; lastClickX_=e.x_root; lastClickY_=e.y_root;
        item.collection->press(e.x-item.left,e.y-item.top,twice);
    }
    void resetClick() override { lastCollection_=-1; }
    void release(const Item& item,const XButtonEvent&) override { item.collection->release(); }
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
    void navigate(const Item& item,ui::detail::TileKey key,bool) override { item.collection->key(key); }
private:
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
