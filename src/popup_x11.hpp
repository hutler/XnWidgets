#pragma once
#include "command_menu.hpp"
#include "icon_x11.hpp"
#include "dock.hpp"
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <codecvt>
#include <locale>
#include <map>

namespace xn::dock::detail {
inline std::string utf8(const std::wstring& text) { return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(text); }
class XCanvas final : public Canvas {
    Display* d_; Drawable target_; GC gc_; XftDraw* draw_; XftFont* font_; double scale_;
    std::map<ui::Color,XftColor> colors_;
    int originX_=0,originY_=0;
    std::optional<SurfaceRect> dirty_;
    int px(int value) const { return int(std::lround(value*scale_)); }
    XftColor& color(ui::Color value) {
        auto [it,added]=colors_.try_emplace(value);
        if (added) {
            XRenderColor c{static_cast<unsigned short>((value>>16&255)*257),
                           static_cast<unsigned short>((value>>8&255)*257),static_cast<unsigned short>((value&255)*257),65535};
            XftColorAllocValue(d_,DefaultVisual(d_,DefaultScreen(d_)),DefaultColormap(d_,DefaultScreen(d_)),&c,&it->second);
        }
        return it->second;
    }
public:
    using Canvas::overlay;
    XCanvas(Display* d,Drawable target,GC gc,XftFont* font,double scale) :
        d_(d),target_(target),gc_(gc),draw_(XftDrawCreate(d,target,DefaultVisual(d,DefaultScreen(d)),DefaultColormap(d,DefaultScreen(d)))),
        font_(font),scale_(scale) {}
    ~XCanvas() {
        if (draw_) XftDrawDestroy(draw_);
        for (auto& entry:colors_) XftColorFree(d_,DefaultVisual(d_,DefaultScreen(d_)),DefaultColormap(d_,DefaultScreen(d_)),&entry.second);
    }
    // A surface pixmap can be just a slice of the full canvas. Shift after scaling.
    void setRegion(Rect pixels,SurfaceRect dirty) {
        originX_=pixels.x; originY_=pixels.y; dirty_=dirty;
    }
    std::optional<SurfaceRect> dirtyRect() const override { return dirty_; }
    double pixelScale() const override { return scale_; }
    bool overlay(int x,int y,int w,int h,const ui::IconRaster& raster) override {
        if (!raster.valid() || w<=0 || h<=0) return false;
        // The destination may be unmapped, obscured or offscreen during docking.
        // Composite on the server without reading back a window with XGetImage.
        auto format=XRenderFindStandardFormat(d_,PictStandardARGB32);
        auto dst=draw_ ? XftDrawPicture(draw_) : 0;
        if (!format || !dst) return false;
        int left=px(x),top=px(y),dw=px(x+w)-left,dh=px(y+h)-top;
        if (dw<=0 || dh<=0 || dw>32767 || dh>32767 || size_t(dw)*dh>67108864) return false;
        auto* img=XCreateImage(d_,DefaultVisual(d_,DefaultScreen(d_)),32,ZPixmap,0,nullptr,dw,dh,32,0);
        if (!img) return false;
        img->data=static_cast<char*>(std::calloc(dh,img->bytes_per_line));
        if (!img->data) {XDestroyImage(img);return false;}
        for (int j=0;j<dh;++j) for (int i=0;i<dw;++i) {
            auto argb=raster.pixels[size_t(j)*raster.height/dh*raster.width+size_t(i)*raster.width/dw];
            auto channel=[&](int s){return (((argb>>s&255)*(argb>>24)+127)/255)<<s;};
            XPutPixel(img,i,j,(argb&0xff000000)|channel(16)|channel(8)|channel(0));
        }
        auto map=XCreatePixmap(d_,target_,dw,dh,32);
        auto gc=XCreateGC(d_,map,0,nullptr);
        XPutImage(d_,map,gc,img,0,0,0,0,dw,dh);
        auto src=XRenderCreatePicture(d_,map,format,0,nullptr);
        XRenderComposite(d_,PictOpOver,src,None,dst,0,0,0,0,left-originX_,top-originY_,dw,dh);
        XRenderFreePicture(d_,src);
        XFreeGC(d_,gc);
        XFreePixmap(d_,map);
        XDestroyImage(img);
        return true;
    }
    bool blit(int x,int y,int w,int h,const ui::IconRaster& raster) override {
        if (!raster.valid() || w<=0 || h<=0) return false;
        desktop::drawRaster(d_,target_,gc_,raster,px(x)-originX_,px(y)-originY_,px(x+w)-px(x),px(y+h)-px(y),
                            [](int,int){return 0u;},[&](ui::Color c){return color(c).pixel;});
        return true;
    }
    void fill(int x,int y,int w,int h,ui::Color c) override {
        if (w<=0 || h<=0) return;
        XSetForeground(d_,gc_,color(c).pixel);
        XFillRectangle(d_,target_,gc_,px(x)-originX_,px(y)-originY_,px(x+w)-px(x),px(y+h)-px(y));
    }
    void text(int x,int y,int w,int h,std::wstring_view value,ui::Color c) override {
        if (!draw_ || !font_ || w<=0 || h<=0) return;
        auto label=utf8(std::wstring(value));
        XRectangle clip{short(px(x)-originX_),short(px(y)-originY_),static_cast<unsigned short>(px(w)),static_cast<unsigned short>(px(h))};
        XftDrawSetClipRectangles(draw_,0,0,&clip,1);
        XftDrawStringUtf8(draw_,&color(c),font_,px(x)-originX_,px(y)-originY_+(px(h)-font_->height)/2+font_->ascent,
                          reinterpret_cast<const FcChar8*>(label.data()),label.size());
        XftDrawSetClip(draw_,nullptr);
    }
    void line(int x,int y,int endX,int endY,ui::Color c) override {
        XSetForeground(d_,gc_,color(c).pixel); XDrawLine(d_,target_,gc_,px(x)-originX_,px(y)-originY_,px(endX)-originX_,px(endY)-originY_);
    }
    void icon(int x,int y,int side,const ui::Icon& image,ui::Color bg,bool enabled) {
        if (const auto* raster=image.rasterFor(side))
            desktop::drawRaster(d_,target_,gc_,*raster,x,y,side,side,
                [bg](int,int){ return bg; },[&](ui::Color rgb){ return color(rgb).pixel; },
                enabled ? 255 : 110);
    }
};
inline int textWidth(Display* display, XftFont* font, const std::wstring& text) {
    if (!font) return 0;
    const auto bytes = utf8(text);
    XGlyphInfo extent{};
    XftTextExtentsUtf8(display,font,reinterpret_cast<const FcChar8*>(bytes.data()),bytes.size(),&extent);
    return extent.xOff;
}

// The transient shares its owner’s event loop. Closing it releases both input grabs.
class X11Popup {
    Display* display_;
    GC gc_;
    XftFont* font_;
    ::Window window_ = 0, owner_ = 0;
    MenuCursor cursor_;
    Point anchor_{};
    Rect work_{};
    std::function<void(int)> switchHeading_;
    ui::Palette palette_ = ui::darkPalette;
    int iconColumn_ = 0;
    int minimumWidth_ = 0, width_ = 0, row_ = 0, visible_ = 0, first_ = 0, pressed_ = -1;
    int hit(int x, int y) const {
        if (x < 0 || x >= width_ || y < 0 || y >= visible_ * row_) return -1;
        const int i = first_ + y / row_;
        return cursor_.rows[i].selectable() ? i : -1;
    }
    void paint() {
        XCanvas canvas(display_,window_,gc_,font_,1);
        for (int n=0; n<visible_; ++n) {
            const int i=first_+n, y=n*row_;
            const auto& item=cursor_.rows[i];
            const auto background=i==cursor_.selected ? palette_.selection : palette_.raised;
            canvas.fill(0,y,width_,row_,background);
            if (item.separator) { canvas.fill(6,y+row_/2,width_-12,1,palette_.border); continue; }
            const auto ink=i==cursor_.selected ? palette_.onSelection : palette_.text;
            if (!item.children.empty()) canvas.text(width_-row_,y,row_,row_,L"›",ink);
            if (item.checked) canvas.text(5,y,row_-5,row_,L"✓",ink);
            if (item.action.icon) {
                const int side=row_*2/3;
                canvas.icon(row_,y+(row_-side)/2,side,*item.action.icon,background,item.selectable());
            }
            const int start=row_+iconColumn_;
            canvas.text(start,y,width_-start-(item.children.empty() ? 5 : row_),row_,
                        item.action.title,item.selectable() ? ink : palette_.muted);
        }
    }
    Rect pageBounds() {
        visible_ = std::min(int(cursor_.rows.size()),work_.h/row_);
        width_ = std::max(minimumWidth_,row_);
        iconColumn_ = std::any_of(cursor_.rows.begin(),cursor_.rows.end(),[](const auto& item) {
            return item.action.icon && item.action.icon->rasterFor(16);
        }) ? row_ : 0;
        for (const auto& item : cursor_.rows)
            width_ = std::max(width_, textWidth(display_,font_,item.action.title)+2*row_+iconColumn_+12);
        width_ = std::min(width_,work_.w);
        const int height = visible_*row_;
        const int x=std::clamp(anchor_.x,work_.x,work_.x+work_.w-width_);
        const int y=std::clamp(anchor_.y,work_.y,work_.y+work_.h-height);
        return {x,y,width_,height};
    }
    void resizePage() {
        const auto r=pageBounds();
        first_=std::max(0,cursor_.selected-visible_+1); pressed_=-1;
        XMoveResizeWindow(display_,window_,r.x,r.y,r.w,r.h);
        paint();
    }
    void choose(int i) {
        cursor_.selected=i;
        if (cursor_.enter()) { resizePage(); return; }
        auto action = i >= 0 ? std::move(cursor_.rows[i].action.invoke) : std::function<void()>{};
        close();
        if (action) action();
    }
public:
    X11Popup(Display* display, GC gc, XftFont* font) : display_(display), gc_(gc), font_(font) {}
    void setFont(XftFont* font) { font_=font; }
    void close() {
        if (!window_) return;
        XUngrabPointer(display_,CurrentTime);
        XUngrabKeyboard(display_,CurrentTime);
        XDestroyWindow(display_,window_);
        window_=owner_=0;
        cursor_.reset(); switchHeading_={};
    }
    void closeFor(::Window owner) { if (owner_==owner) close(); }
    bool belongsTo(::Window owner) const { return owner_==owner; }
    void syncChecks(const DesktopMenu& items) {
        if (cursor_.rows.size()!=items.size()) return;
        for (size_t i=0;i<items.size();++i) cursor_.rows[i].checked=items[i].checked;
        paint();
    }
    bool open(::Window owner, Point anchor, Rect work, int row, const ui::Palette& palette, DesktopMenu items, std::function<void(int)> switchHeading={},
              int selected=-1, int minimumWidth=0) {
        close();
        if (items.empty() || work.w < 1 || work.h < 1) return false;
        row_ = std::clamp(row,1,work.h);
        cursor_.reset(std::move(items));
        anchor_=anchor; work_=work; switchHeading_=std::move(switchHeading);
        minimumWidth_=minimumWidth;
        const auto bounds=pageBounds();
        const int x=bounds.x,y=bounds.y,height=bounds.h;
        XSetWindowAttributes attributes{};
        attributes.override_redirect=True;
        attributes.event_mask=ExposureMask|PointerMotionMask|ButtonPressMask|ButtonReleaseMask|KeyPressMask;
        window_=XCreateWindow(display_,DefaultRootWindow(display_),x,y,width_,height,0,CopyFromParent,
                              InputOutput,CopyFromParent,CWOverrideRedirect|CWEventMask,&attributes);
        XSetTransientForHint(display_,window_,owner);
        Atom type=XInternAtom(display_,"_NET_WM_WINDOW_TYPE_POPUP_MENU",False);
        XChangeProperty(display_,window_,XInternAtom(display_,"_NET_WM_WINDOW_TYPE",False),XA_ATOM,32,
                        PropModeReplace,reinterpret_cast<const unsigned char*>(&type),1);
        XMapRaised(display_,window_);
        if (XGrabPointer(display_,window_,False,PointerMotionMask|ButtonPressMask|ButtonReleaseMask,
                         GrabModeAsync,GrabModeAsync,None,None,CurrentTime)!=GrabSuccess) {
            XDestroyWindow(display_,window_); window_=0; return false;
        }
        if (XGrabKeyboard(display_,window_,False,GrabModeAsync,GrabModeAsync,CurrentTime)!=GrabSuccess) {
            XUngrabPointer(display_,CurrentTime); XDestroyWindow(display_,window_); window_=0; return false;
        }
        owner_=owner; palette_=palette; cursor_.selected=selected; pressed_=-1;
        first_=std::max(0,selected-visible_+1);
        paint(); return true;
    }
    bool dispatch(XEvent& e) {
        if (!window_ || e.xany.window!=window_) return false;
        if (e.type==Expose && !e.xexpose.count) paint();
        if (e.type==MotionNotify) {
            const int i=hit(e.xmotion.x,e.xmotion.y);
            if (cursor_.selected!=i) {cursor_.selected=i; paint();}
        }
        if (e.type==ButtonPress) {
            const auto& b=e.xbutton;
            if (b.button==Button4 || b.button==Button5) {
                first_=std::clamp(first_+(b.button==Button4?-1:1),0,int(cursor_.rows.size())-visible_);
                cursor_.selected=hit(b.x,b.y); paint();
            } else if (b.x<0 || b.x>=width_ || b.y<0 || b.y>=row_*visible_ || b.button!=Button1) close();
            else {cursor_.selected=pressed_=hit(b.x,b.y); paint();}
        } else if (e.type==ButtonRelease && e.xbutton.button==Button1) {
            const int i=hit(e.xbutton.x,e.xbutton.y);
            if (i>=0 && i==pressed_) choose(i);
            else pressed_=-1;
        } else if (e.type==KeyPress) {
            const auto key=XLookupKeysym(&e.xkey,0);
            if (key==XK_Escape) close();
            else if ((key==XK_Return || key==XK_KP_Enter || key==XK_space) && cursor_.selected>=0) choose(cursor_.selected);
            else if (key==XK_Right || key==XK_Left) {
                bool changed=key==XK_Right ? cursor_.enter() : cursor_.back();
                if (changed) resizePage();
                else if (switchHeading_ && cursor_.atRoot()) { auto next=switchHeading_; next(key==XK_Right ? 1 : -1); }
            } else if (key==XK_Down || key==XK_Up || key==XK_Home || key==XK_End) {
                if (key==XK_Home || key==XK_End) cursor_.selected=-1;
                cursor_.step(key==XK_Down || key==XK_Home ? 1 : -1);
                if (cursor_.selected>=0) first_=std::clamp(first_,cursor_.selected-visible_+1,cursor_.selected);
                paint();
            }
        }
        return true;
    }
};

}
