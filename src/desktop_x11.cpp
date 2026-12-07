#include "desktop_host.hpp"
#include "skin_x11.hpp"
#include "contrast_x11.hpp"
#include "xn/ui.hpp"
#include "xn/native_panel.hpp"
#include "text_x11.hpp"
#include "x11_connection.hpp"
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <algorithm>
#include <map>
#include <memory>
#include <cstdlib>
#include <cctype>

namespace xn::desktop {
namespace {
class X11Window final : public Window {
public:
    Display* display;
    ::Window handle;
    bool closed = false;
    X11Window(Display* d, ::Window w, int width, bool embedded=false) : display(d), handle(w), width_(width), embedded_(embedded), contrast_(d) {
        int s = DefaultScreen(d);
        draw_ = XftDrawCreate(d, w, DefaultVisual(d, s), DefaultColormap(d, s));
        gc_ = XCreateGC(d, w, 0, nullptr);
        XSelectInput(d,w,StructureNotifyMask|ExposureMask|KeyPressMask|ButtonPressMask|ButtonReleaseMask|
                        PointerMotionMask|LeaveWindowMask|FocusChangeMask|PropertyChangeMask);
    }
    ~X11Window() {
        if (font_) XftFontClose(display, font_);
        if (draw_) XftDrawDestroy(draw_);
        XFreeGC(display, gc_);
        text_.reset();
        if (handle && !embedded_) XDestroyWindow(display, handle);
    }
    void setTitle(const std::string& title) override {
        XStoreName(display, handle, title.c_str());
        XChangeProperty(display, handle, XInternAtom(display, "_NET_WM_NAME", False),
            XInternAtom(display, "UTF8_STRING", False), 8, PropModeReplace,
            reinterpret_cast<const unsigned char*>(title.data()), static_cast<int>(title.size()));
    }
    void close() override { closed = true; }
    void topmost(bool enabled) override {
        if (embedded_) return;
        Atom state = XInternAtom(display, "_NET_WM_STATE", False);
        XEvent e{};
        e.xclient.type = ClientMessage;
        e.xclient.window = handle;
        e.xclient.message_type = state;
        e.xclient.format = 32;
        e.xclient.data.l[0] = enabled ? 1 : 0;
        e.xclient.data.l[1] = XInternAtom(display, "_NET_WM_STATE_ABOVE", False);
        e.xclient.data.l[3] = 1;
        XSendEvent(display, DefaultRootWindow(display), False,
                   SubstructureRedirectMask | SubstructureNotifyMask, &e);
    }
    void present(const Content& content) override {
        if (!font_ || content.fontSize != content_.fontSize) {
            if (font_) XftFontClose(display, font_);
            std::string name = "sans:pixelsize=" + std::to_string(content.fontSize);
            font_ = XftFontOpenName(display, DefaultScreen(display), name.c_str());
        }
        cursors_.resize(content.items.size());
        for (size_t i=0;i<content.items.size();++i) if (content.items[i].editable) {
            if (!text_) text_=std::make_unique<TextServices>(display,handle);
            if (i>=content_.items.size() || content_.items[i].text!=content.items[i].text)
                cursors_[i]={};
        }
        content_ = content;
        content_.layout([this](const std::string& text) { return textWidth(text); });
        hover_ = hit(pointerX_, pointerY_);
        if (!canFocus(focus_)) focus_ = -1;
        if (!canFocus(pressed_)) pressed_ = -1;
        XSetWindowBackground(display, handle, color(content.background).pixel);
        paint();
    }
    void focus(int i) override {
        if (!canFocus(i)) return;
        if (focus_!=i && text_) text_->cancelPaste();
        focus_ = i;
        XWindowAttributes attr{};
        pendingFocus_ = XGetWindowAttributes(display,handle,&attr) && attr.map_state!=IsViewable;
        if (!pendingFocus_)
            XSetInputFocus(display,handle,RevertToParent,CurrentTime);
        if (text_) text_->focus(content_.items[i].editable);
        paint();
    }
    void rememberFocus() override {
        ::Window current; int revert;
        XGetInputFocus(display,&current,&revert);
        pendingFocus_ = current==handle && canFocus(focus_);
    }
    void resumeFocus() override {
        if (!pendingFocus_) return;
        XWindowAttributes attr{};
        if (!XGetWindowAttributes(display,handle,&attr) || attr.map_state!=IsViewable) return;
        pendingFocus_=false; focus(focus_);
    }
    void event(XEvent& e) override {
        if (contrast_.changed(e)) { paint(); return; }
        if (e.xany.window != handle) return;
        if (text_ && (e.type==SelectionNotify || e.type==SelectionRequest || e.type==PropertyNotify)) {
            std::string pasted;
            const int i=text_->selection(e,pasted);
            if (i>=0 && i==focus_ && canFocus(i) && content_.items[i].editable) replace(std::move(pasted));
            return;
        }
        switch (e.type) {
        case MapNotify: resumeFocus(); break;
        case Expose: if (!e.xexpose.count) { resumeFocus(); paint(); } break;
        case FocusIn: case FocusOut:
            hasFocus_ = e.type==FocusIn;
            if (text_) text_->focus(hasFocus_ && canFocus(focus_) && content_.items[focus_].editable);
            paint(); break;
        case ConfigureNotify: width_ = e.xconfigure.width; hover_ = hit(pointerX_, pointerY_); paint(); break;
        case MotionNotify: {
            pointerX_ = e.xmotion.x; pointerY_ = e.xmotion.y;
            int hovered = hit(pointerX_, pointerY_);
            if (dragging_ && canFocus(focus_)) {
                cursors_[focus_].move(position(pointerX_,pointerY_),true);
                paint(); break;
            }
            if (hovered != hover_) { hover_ = hovered; paint(); }
            break;
        }
        case LeaveNotify: pointerX_ = pointerY_ = hover_ = -1; paint(); break;
        case ButtonPress:
            if (e.xbutton.button == Button1) {
                pressed_ = hit(e.xbutton.x, e.xbutton.y);
                focus(pressed_);
                dragging_ = pressed_>=0 && content_.items[pressed_].editable;
                if (dragging_) {
                    cursors_[pressed_].move(position(e.xbutton.x,e.xbutton.y),e.xbutton.state&ShiftMask);
                    paint();
                }
            }
            break;
        case ButtonRelease:
            if (e.xbutton.button == Button1) {
                int clicked = pressed_;
                dragging_=false;
                pressed_ = -1;
                paint();
                if (clicked >= 0 && hit(e.xbutton.x, e.xbutton.y) == clicked && content_.items[clicked].button && activate) activate(clicked);
            }
            break;
        case KeyPress: {
            KeySym key = XLookupKeysym(&e.xkey, 0);
            if (key == XK_Tab || key == XK_ISO_Left_Tab) {
                int count = static_cast<int>(content_.items.size());
                bool back = e.xkey.state & ShiftMask;
                int i = focus_ < 0 && back ? 0 : focus_;
                for (int n = 0; n < count; ++n) {
                    i = (i + count + (back ? -1 : 1)) % count;
                    if (canFocus(i)) { focus(i); break; }
                }
            } else if (canFocus(focus_) && content_.items[focus_].editable && editKey(e.xkey,key)) {
                break;
            } else if ((key == XK_space || key == XK_Return || key == XK_KP_Enter) && canFocus(focus_) && content_.items[focus_].button && activate) {
                activate(focus_);
            } else if (key < 128 && activate) {
                for (size_t i = 0; i < content_.items.size(); ++i) {
                    const auto& item = content_.items[i];
                    if (item.shortcut && canFocus(int(i)) && std::toupper(item.shortcut) == std::toupper(int(key)) &&
                        item.ctrl == bool(e.xkey.state & ControlMask) && item.shift == bool(e.xkey.state & ShiftMask) &&
                        item.alt == bool(e.xkey.state & Mod1Mask)) { activate(int(i)); break; }
                }
            }
            break;
        }
        }
    }
private:
    Content content_;
    int width_, focus_ = -1, pressed_ = -1, hover_ = -1;
    int pointerX_ = -1, pointerY_ = -1;
    bool embedded_, pendingFocus_ = false, hasFocus_ = false, dragging_ = false;
    std::vector<TextCursor> cursors_;
    std::unique_ptr<TextServices> text_;
    X11Contrast contrast_;
    GC gc_;
    XftDraw* draw_ = nullptr;
    XftFont* font_ = nullptr;
    std::map<std::uint32_t, XftColor> colors_;
    bool canFocus(int i) const {
        return i >= 0 && static_cast<size_t>(i) < content_.items.size() &&
               (content_.items[i].button || content_.items[i].editable) && content_.items[i].enabled;
    }
    int hit(int x, int y) const {
        if (x < content_.padding || x >= width_ - content_.padding) return -1;
        for (size_t i = 0; i < content_.items.size(); ++i) {
            const auto& item = content_.items[i];
            if (x >= item.left && (!item.tool || x < item.left + item.width) &&
                y >= item.top && y < item.top + item.height && canFocus(static_cast<int>(i)))
                return static_cast<int>(i);
        }
        return -1;
    }
    const XftColor& color(std::uint32_t rgb) {
        auto [it, fresh] = colors_.try_emplace(rgb);
        if (fresh) {
            XColor c{};
            c.red = ((rgb >> 16) & 255) * 257;
            c.green = ((rgb >> 8) & 255) * 257;
            c.blue = (rgb & 255) * 257;
            XAllocColor(display, DefaultColormap(display, DefaultScreen(display)), &c);
            it->second = {c.pixel, {c.red, c.green, c.blue, 65535}};
        }
        return it->second;
    }
    int textWidth(std::string_view text) const {
        XGlyphInfo ext{};
        if (font_) XftTextExtentsUtf8(display, font_, reinterpret_cast<const FcChar8*>(text.data()),
                                      static_cast<int>(text.size()), &ext);
        return ext.xOff;
    }
    int pad() const { return std::max(3,content_.fontSize/3); }
    int lineHeight() const { return font_ ? font_->height+2 : content_.fontSize+2; }
    size_t nearest(const std::string& s,size_t start,int pixel) const {
        const auto end=lineEnd(s,start);
        // Binary search byte offsets, snapping candidate breaks onto UTF-8 boundaries.
        size_t low=start, high=end;
        while (low<high) {
            auto mid=low+(high-low)/2;
            while (mid>low && (static_cast<unsigned char>(s[mid])&0xc0)==0x80) --mid;
            auto next=nextCharacter(s,mid);
            int left=textWidth(std::string_view(s).substr(start,mid-start));
            int right=textWidth(std::string_view(s).substr(start,next-start));
            if (pixel < left+(right-left+1)/2) high=mid; else low=next;
        }
        return low;
    }
    size_t position(int x,int y) const {
        const auto& item=content_.items[focus_];
        const auto& cur=cursors_[focus_];
        size_t start=cur.firstLine;
        for (int line=std::max(0,y-item.top-pad())/lineHeight(); line>0 && item.multiline; --line) {
            auto end=lineEnd(item.text,start);
            if (end==item.text.size()) break;
            start=end+1;
        }
        return nearest(item.text,start,x-item.left-pad()+cur.scrollX);
    }
    void replace(std::string input) {
        auto& item=content_.items[focus_];
        auto& cur=cursors_[focus_];
        bool changed=cur.replace(item.text,std::move(input),item.multiline,item.maxLength);
        cur.firstLine=lineStart(item.text,std::min(cur.firstLine,item.text.size()));
        paint();
        if (changed && edited) {
            const auto value=item.text;
            edited(focus_,value);
        }
    }
    bool editKey(XKeyEvent& e,KeySym key) {
        auto& cur=cursors_[focus_];
        const auto& item=content_.items[focus_];
        const auto& s=item.text;
        const bool ctrl=e.state&ControlMask, shift=e.state&ShiftMask;
        if (ctrl && (key==XK_c || key==XK_x)) {
            if (cur.end()!=cur.begin()) {
                text_->copy(s.substr(cur.begin(),cur.end()-cur.begin()),e.time);
                if (key==XK_x) replace({});
            }
        } else if (ctrl && key==XK_v) text_->paste(focus_,e.time);
        else if (ctrl && key==XK_a) { cur.anchor=0; cur.caret=s.size(); }
        else if (key==XK_Home) cur.move(ctrl ? 0 : lineStart(s,cur.caret),shift);
        else if (key==XK_End) cur.move(ctrl ? s.size() : lineEnd(s,cur.caret),shift);
        else if (key==XK_Left) cur.move(!shift && cur.begin()!=cur.end() ? cur.begin() : previousCharacter(s,cur.caret),shift);
        else if (key==XK_Right) cur.move(!shift && cur.begin()!=cur.end() ? cur.end() : nextCharacter(s,cur.caret),shift);
        else if (key==XK_Up || key==XK_Down) {
            auto start=lineStart(s,cur.caret), end=lineEnd(s,cur.caret);
            int x=textWidth(std::string_view(s).substr(start,cur.caret-start));
            if (key==XK_Up && start) cur.move(nearest(s,lineStart(s,start-1),x),shift);
            if (key==XK_Down && end<s.size()) cur.move(nearest(s,end+1,x),shift);
        } else if (key==XK_BackSpace || key==XK_Delete) {
            if (cur.begin()==cur.end()) cur.anchor=key==XK_BackSpace ? previousCharacter(s,cur.caret) : nextCharacter(s,cur.caret);
            replace({}); return true;
        } else if (key==XK_Return || key==XK_KP_Enter) {
            if (item.multiline) replace("\n");
            return true;
        } else {
            if (ctrl || (e.state&Mod1Mask)) return false;
            auto bytes=text_->lookup(e,key);
            if (!bytes.empty() && static_cast<unsigned char>(bytes.front())>=32) replace(std::move(bytes));
            return true;
        }
        paint(); return true;
    }
    void paintText(size_t index,int width,ui::Color ink,ui::Color selection) {
        if (!draw_ || !font_) return;
        const auto& item=content_.items[index];
        auto& cur=cursors_[index];
        const auto& s=item.text;
        auto start=lineStart(s,cur.caret);
        const int inner=std::max(1,width-2*pad()), height=std::max(1,item.height-2*pad());
        const int rows=std::max(1,height/lineHeight());
        const int cx=textWidth(std::string_view(s).substr(start,cur.caret-start));
        cur.scrollX=std::clamp(cur.scrollX,std::max(0,cx-inner+1),cx);
        cur.firstLine=std::min(start,cur.firstLine);
        size_t earliest=start;
        for (int i=1;i<rows && earliest;++i) earliest=lineStart(s,earliest-1);
        cur.firstLine=std::max(cur.firstLine,earliest);
        const int x=item.left+pad(), top=item.top+(item.multiline ? pad() : (item.height-lineHeight())/2);
        XRectangle clip{short(x),short(top),static_cast<unsigned short>(inner),static_cast<unsigned short>(height)};
        XftDrawSetClipRectangles(draw_,0,0,&clip,1);
        XSetClipRectangles(display,gc_,0,0,&clip,1,Unsorted);
        for (size_t pos=cur.firstLine, line=0; line<static_cast<size_t>(rows); ++line) {
            const auto end=lineEnd(s,pos);
            const int y=top+int(line)*lineHeight(), left=x-cur.scrollX;
            auto pixel=[&](size_t at){return left+textWidth(std::string_view(s).substr(pos,at-pos));};
            const size_t a=std::clamp(cur.begin(),pos,end), b=std::clamp(cur.end(),pos,end);
            if (a<b || (cur.begin()<=end && cur.end()>end)) {
                const int l=pixel(a), r=pixel(b)+(cur.end()>end ? pad() : 0);
                XSetForeground(display,gc_,color(selection).pixel); XFillRectangle(display,handle,gc_,l,y,std::max(1,r-l),lineHeight());
            }
            XftDrawStringUtf8(draw_,&color(ink),font_,left,y+font_->ascent,
                              reinterpret_cast<const FcChar8*>(s.data()+pos),int(end-pos));
            if (int(index)==focus_ && hasFocus_ && cur.caret>=pos && cur.caret<=end) {
                XSetForeground(display,gc_,color(ink).pixel);
                XDrawLine(display,handle,gc_,pixel(cur.caret),y,pixel(cur.caret),y+lineHeight()-1);
            }
            if (end==s.size()) break;
            pos=end+1;
        }
        XSetClipMask(display,gc_,None);
    }
    void paintIcon(const Item& item, int left, int side, std::uint32_t background,
                   const ui::SkinAtlas* atlas, int row, int width) {
        const auto* raster = item.icon->rasterFor(side);
        if (!raster) return;
        const int screen = DefaultScreen(display);
        Visual* visual = DefaultVisual(display, screen);
        XImage* image = XCreateImage(display, visual, DefaultDepth(display, screen), ZPixmap, 0,
                                     nullptr, side, side, 32, 0);
        if (!image) return;
        image->data = static_cast<char*>(std::calloc(side, image->bytes_per_line));
        if (image->data) {
            SliceAxis columns{}, rows{};
            if (atlas) {
                columns = sliceAxis(width, *atlas, content_.scale);
                rows = sliceAxis(item.height, *atlas, content_.scale);
            }
            for (int y = 0; y < side; ++y) {
                for (int x = 0; x < side; ++x) {
                    const auto argb = raster->pixels[size_t(y * raster->height / side) * raster->width + x * raster->width / side];
                    const auto alpha = argb >> 24;
                    if (atlas) background = atlas->pixels[(row * atlas->tile + rows.source(y + (item.height-side)/2)) *
                                                          atlas->tile + columns.source(x + left - item.left)];
                    auto channel = [&](int shift) {
                        return (((argb >> shift & 255) * alpha + (background >> shift & 255) * (255 - alpha)) / 255);
                    };
                    auto packed = [](unsigned value, unsigned long mask) {
                        const unsigned long unit = mask & -mask;
                        return unit ? ((value * (mask / unit) + 127) / 255) * unit : 0ul;
                    };
                    unsigned long pixel = visual->c_class == TrueColor ?
                        packed(channel(16), visual->red_mask) | packed(channel(8), visual->green_mask) | packed(channel(0), visual->blue_mask) :
                        color(channel(16) << 16 | channel(8) << 8 | channel(0)).pixel;
                    XPutPixel(image, x, y, pixel);
                }
            }
            XPutImage(display, handle, gc_, image, 0, 0, left, item.top + (item.height - side) / 2, side, side);
        }
        XDestroyImage(image);
    }
    void paint() {
        XClearWindow(display, handle);
        const auto* art = content_.artwork && !contrast_.enabled() ? content_.artwork.get() : nullptr;
        for (size_t i = 0; i < content_.items.size(); ++i) {
            const auto& item = content_.items[i];
            const int x = item.left, available = width_ - x - content_.padding;
            const int w = item.tool ? std::min(item.width, available) : available;
            if (w < 1) continue;
            const bool focused = static_cast<int>(i) == focus_, pressed = static_cast<int>(i) == pressed_;
            const auto background = pressed && item.button ? content_.accent : item.background;
            const int row = !item.enabled ? 3 : (item.editable ? focused && hasFocus_ : pressed) ? 2 : static_cast<int>(i) == hover_ ? 1 : 0;
            const auto* atlas = art && (item.button || item.editable) ? (item.editable ? &art->fields : &art->buttons) : nullptr;
            const bool skinned = atlas && drawAtlas(display, handle, gc_, x, item.top, w, item.height,*atlas,row,content_.scale);
            if (!skinned) {
                XSetForeground(display, gc_, color(background).pixel);
                XFillRectangle(display, handle, gc_, x, item.top, w, item.height);
            }
            if ((item.button || item.editable) && (!skinned || focused)) {
                XSetForeground(display, gc_, color(focused ? content_.accent : item.border).pixel);
                XDrawRectangle(display, handle, gc_, x, item.top, w-1, item.height-1);
            }
            if (item.editable) { paintText(i,w,skinned ? atlas->text[row] : item.foreground,content_.accent); continue; }
            int textInset = 0;
            if (item.icon) {
                const int size = std::min({item.iconSize, w, item.height});
                const int inset = item.iconOnly ? (w - size) / 2 : std::min((w-size)/2, content_.fontSize/2);
                paintIcon(item, x+inset, size, background, skinned ? &art->buttons : nullptr, row, w);
                textInset = inset + size + content_.fontSize/2;
            }
            if (item.iconOnly || !font_ || !draw_) continue;
            auto* str = reinterpret_cast<const FcChar8*>(item.text.data());
            int len = static_cast<int>(item.text.size());
            XGlyphInfo ext{};
            XftTextExtentsUtf8(display, font_, str, len, &ext);
            XRectangle clip{static_cast<short>(x), static_cast<short>(item.top),
                            static_cast<unsigned short>(w), static_cast<unsigned short>(item.height)};
            XftDrawSetClipRectangles(draw_, 0, 0, &clip, 1);
            int left = item.button ? textInset + std::max(2, (w - textInset - ext.xOff) / 2) : 0;
            XftDrawStringUtf8(draw_, &color(skinned ? art->buttons.text[row] : item.foreground), font_, x + left,
                item.top + (item.height + font_->ascent - font_->descent) / 2, str, len);
        }
        if (draw_ && font_ && canFocus(hover_) && pressed_ < 0) {
            const auto& item = content_.items[hover_];
            if (item.tooltip.empty()) return;
            const int w = std::min(width_, textWidth(item.tooltip) + 10);
            const int x = std::max(0, std::min(item.left, width_ - w));
            const int y = item.top + item.height;
            XSetForeground(display, gc_, color(item.foreground).pixel);
            XFillRectangle(display, handle, gc_, x, y, w, font_->height + 6);
            XftDrawSetClip(draw_, nullptr);
            XftDrawStringUtf8(draw_, &color(item.background), font_, x+5, y+3+font_->ascent,
                              reinterpret_cast<const FcChar8*>(item.tooltip.data()), int(item.tooltip.size()));
        }
    }
};
}

std::unique_ptr<Window> embed(dock::NativeHandle parent) {
    return std::make_unique<X11Window>(static_cast<Display*>(parent.display),parent.xid,1,true);
}
int open(const std::string& title, int width, int height, const std::function<void(Window&)>& opened) {
    std::unique_ptr<Display, decltype(&XCloseDisplay)> connection(openX11Connection(), XCloseDisplay);
    Display* d = connection.get();
    if (!d) return 1;
    const int screen = DefaultScreen(d);
    auto handle = XCreateSimpleWindow(d, RootWindow(d, screen), 0, 0, std::max(1, width),
        std::max(1, height), 0, BlackPixel(d, screen), WhitePixel(d, screen));
    X11Window window(d, handle, width);
    window.setTitle(title);
    Atom protocols = XInternAtom(d, "WM_PROTOCOLS", False);
    Atom deleteWindow = XInternAtom(d, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(d, handle, &deleteWindow, 1);
    XMapWindow(d, handle);
    bool shown = false;
    while (!window.closed) {
        XEvent event;
        XNextEvent(d, &event);
        if (XFilterEvent(&event,None)) continue;
        if (event.type == MapNotify && event.xmap.window == handle && !shown) {
            shown = true;
            if (opened) opened(window);
        }
        if (event.type == ClientMessage && event.xclient.message_type == protocols &&
            static_cast<Atom>(event.xclient.data.l[0]) == deleteWindow) window.close();
        if (event.type == DestroyNotify && event.xdestroywindow.window == handle) { window.handle = 0; window.close(); }
        if (!window.closed) window.event(event);
    }
    return 0;
}
}
