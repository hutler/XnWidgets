#include "window_x11.hpp"

namespace xn::desktop {
static std::optional<ui::detail::TileKey> tileKey(KeySym key) {
    using K=ui::detail::TileKey;
    switch(key) {
    case XK_Left: return K::left;
    case XK_Right: return K::right;
    case XK_Up: return K::up;
    case XK_Down: return K::down;
    case XK_Home: return K::home;
    case XK_End: return K::end;
    case XK_Page_Up: return K::pageUp;
    case XK_Page_Down: return K::pageDown;
    case XK_Return: case XK_KP_Enter: return K::enter;
    default: return {};
    }
}

bool X11Canvas::key(const Item& item,KeySym key,bool range) {
    auto mapped=tileKey(key);
    if (!mapped) return false;
    navigate(item,*mapped,range);
    return true;
}

void X11Canvas::paint(const Item& item,int width,bool focus) {
    host.paintCollection(item,width,focus);
}

void X11Window::paintCollection(const Item& item,int width,bool focus) {
    using namespace ui::detail;
    int height=item.height;
    if (!height) return;
    if (item.tiles) item.tiles->resize(width,height,content_.scale);
    else item.collection->resize(width,height,content_.scale);
    const auto bounds=item.rect().inside(clipFor(item));
    setClip(bounds);
    TilePainter p;
    p.fill=[&](TileRect r,ui::Color ink) {
        XSetForeground(display,gc_,color(ink).pixel);
        XFillRectangle(display,handle,gc_,item.left+r.x,item.top+r.y,r.w,r.h);
    };
    p.text=[&](TileRect r,const std::wstring& value,ui::Color ink) {
        if (!draw_ || !font_) return;
        int x=item.left+r.x,y=item.top+r.y;
        auto clipped=FormRect{x,y,r.w,r.h}.inside(bounds);
        XRectangle region{short(clipped.x),short(clipped.y),static_cast<unsigned short>(clipped.w),static_cast<unsigned short>(clipped.h)};
        XftDrawSetClipRectangles(draw_,0,0,&region,1);
        auto text=std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(value);
        XftDrawStringUtf8(draw_,&color(ink),font_,x,y+(r.h+font_->ascent-font_->descent)/2,
                          reinterpret_cast<const FcChar8*>(text.data()),static_cast<int>(text.size()));
    };
    p.image=[&](TileRect r,const ui::IconRaster& image,ui::Color bg) {
        paintRaster(item,image,item.left+r.x,item.top+r.y,r.w,r.h,bg,nullptr,0,width);
    };
    auto palette=ui::lightPalette;
    palette.background=item.background; palette.surface=item.surface; palette.text=item.foreground;
    palette.selection=item.selection; palette.onSelection=item.onSelection; palette.accent=content_.accent;
    palette.border=item.border; palette.muted=item.muted;
    if (item.tiles) item.tiles->paint(p,palette,focus);
    else item.collection->paint(p,palette,focus);
    XSetClipMask(display,gc_,None);
    if (draw_) XftDrawSetClip(draw_,nullptr);
}
}
