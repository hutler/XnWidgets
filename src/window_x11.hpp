#pragma once
#include "desktop_host.hpp"
#include "files_x11.hpp"
#include "popup_x11.hpp"
#include "workspace_layout_x11.hpp"
#include "tile_peer.hpp"
#include "collection_peer.hpp"
#include <codecvt>
#include <locale>
#include "skin_x11.hpp"
#include "contrast_x11.hpp"
#include "xn/ui.hpp"
#include "xn/native_panel.hpp"
#include "text_x11.hpp"
#include "x11_connection.hpp"
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <X11/cursorfont.h>
#include <algorithm>
#include <map>
#include <memory>
#include <cstdlib>
#include <cctype>
#include <cwctype>

namespace xn::desktop {
class X11Window;

// Each window creates an input adapter only for the kinds of collections it hosts.
class X11Canvas {
public:
    explicit X11Canvas(X11Window& owner) : host(owner) {}
    virtual ~X11Canvas() = default;
    virtual void bind() {}
    virtual bool editing() const { return false; }
    virtual void reposition() {}
    virtual bool editorEvent(XEvent&) { return false; }
    virtual void cancel(int) {}
    virtual void paste(int,const std::string&) {}
    virtual void ungrab() {}
    virtual void move(const Item&,const XMotionEvent&)=0;
    virtual void press(int,const XButtonEvent&)=0;
    virtual void resetClick()=0;
    virtual void release(const Item&,const XButtonEvent&)=0;
    virtual void scroll(const Item&,int,bool)=0;
    virtual void context(const Item&,ui::TilePointer)=0;
    virtual bool menu(int,const Item&)=0;
    virtual void navigate(const Item&,ui::detail::TileKey,bool)=0;
    virtual bool key(const Item&,KeySym,bool);
    virtual void paint(const Item&,int,bool);
protected:
    X11Window& host;
    int lastClickX_=0,lastClickY_=0;
    Time lastClick_=0;
};
using CanvasFactory = std::unique_ptr<X11Canvas> (*)(X11Window&);
inline std::atomic<CanvasFactory> rowCanvas{nullptr}, tileCanvas{nullptr};

class X11Window final : public Window {
public:
    Display* display;
    ::Window handle;
    bool closed = false;
    X11Window(Display* d, ::Window w, int width, int height, bool embedded=false);
    ~X11Window();
    void setTitle(const std::string& title) override;
    void close() override { closed = true; }
    void setMenus(const std::vector<ui::Menu>& menus) override { menus_=menus; }
    void topmost(bool enabled) override;
    bool systemDark() override { return contrast_.dark(); }
    void present(const Content& content) override;
    void redrawItem(int i) override;
    bool menuAnchor(int index,int& x,int& y) const override;
    int focusedItem() const override { return hasFocus_ || (rowInput_ && rowInput_->editing()) || (tileInput_ && tileInput_->editing()) ? focus_ : -1; }
    void focus(int i) override;
    void focusTextEnd(int index) override;
    void rememberFocus() override;
    void resumeFocus() override;
    void restorePanelFocus() override;
    bool popupEvent(XEvent& e) override { return comboPopup_ && comboPopup_->dispatch(e); }
    void event(XEvent& e) override;
private:
    Content content_;
    std::unique_ptr<dock::detail::X11Popup> comboPopup_;
    int comboOwner_=-1, openedIndex_=-1;
    std::vector<ui::Menu> menus_;
    int menuHeight() const { return menus_.empty() ? 0 : content_.fontSize*2; }
    static std::string menuCaption(const std::wstring& label);
    int headingLeft(int index) const;
    int headingAt(int x) const;
    void openHeading(int i);
    void openCommands(const std::vector<ui::Command>& commands,int x,int y,std::function<void(int)> next={});
    bool formMenuKey(KeySym key,unsigned state);
    void openCombo(int i);
    int dragPort_=-1,dragInset_=0;
    FormRect clipFor(const Item& item) const;
    void arrange();
    int portAt(int x,int y) const;
    FormRect scrollThumb(const ScrollPort& p) const;
    bool scrollTo(int index,int offset);
    void reveal(int i);
    friend class X11Canvas;
    friend class X11Rows;
    friend class X11Tiles;
    std::unique_ptr<Xdnd> files_;
    std::unique_ptr<X11Canvas> tileInput_,rowInput_;
    X11Canvas* canvas(int i) const;
    int width_,height_;
    int focus_ = -1, pressed_ = -1, hover_ = -1;
    int pointerX_ = -1, pointerY_ = -1;
    bool embedded_, pendingFocus_ = false, hasFocus_ = false, dragging_ = false;
    std::vector<TextCursor> cursors_;
    std::unique_ptr<TextServices> text_;
    X11Contrast contrast_;
    GC gc_;
    XftDraw* draw_ = nullptr;
    XftFont* font_ = nullptr;
    std::map<std::uint32_t, XftColor> colors_;
    Cursor resizeX_=None, resizeY_=None;
    int dividerInset_=0;
    double dividerStart_=0;
    void updateCursor(int i);
    void moveDivider(int i,int x,int y);
    bool cancelDivider();
    bool canFocus(int i) const;
    int hit(int x, int y) const;
    const XftColor& color(std::uint32_t rgb);
    int textWidth(std::string_view text) const;
    int pad() const { return std::max(3,content_.fontSize/3); }
    int lineHeight() const { return font_ ? font_->height+2 : content_.fontSize+2; }
    size_t nearest(const std::string& s,size_t start,int pixel) const;
    size_t position(int x,int y) const;
    void replace(std::string input);
    bool editKey(XKeyEvent& e,KeySym key);
    void paintText(size_t index,int width,ui::Color ink,ui::Color selection);
    void paintIcon(const Item& item, int left, int side, std::uint32_t background, const ui::SkinAtlas* atlas, int row, int width);
    void paintRaster(const Item& item,const ui::IconRaster& raster,int left,int top,int w,int h, ui::Color background,const ui::SkinAtlas* atlas,int row,int width);
    int thumbRadius(const Item& item) const;
    void slideAt(int index,int x);
    bool sliderKey(int index,SliderState slider,KeySym key);
    void paintSlider(const Item& item,bool focused);
    void paintCollection(const Item& item,int width,bool focus);
    void setClip(FormRect bounds);
    void paint();
};
}
