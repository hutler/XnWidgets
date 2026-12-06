#include "desktop_host.hpp"
#include "x11_connection.hpp"
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <algorithm>
#include <map>
#include <memory>

namespace xn::desktop {
namespace {
class X11Window final : public Window {
public:
    Display* display;
    ::Window handle;
    bool closed = false;
    X11Window(Display* d, ::Window w, int width) : display(d), handle(w), width_(width) {
        int s = DefaultScreen(d);
        draw_ = XftDrawCreate(d, w, DefaultVisual(d, s), DefaultColormap(d, s));
        gc_ = XCreateGC(d, w, 0, nullptr);
    }
    ~X11Window() {
        if (font_) XftFontClose(display, font_);
        if (draw_) XftDrawDestroy(draw_);
        XFreeGC(display, gc_);
        if (handle) XDestroyWindow(display, handle);
    }
    void setTitle(const std::string& title) override {
        XStoreName(display, handle, title.c_str());
        XChangeProperty(display, handle, XInternAtom(display, "_NET_WM_NAME", False),
            XInternAtom(display, "UTF8_STRING", False), 8, PropModeReplace,
            reinterpret_cast<const unsigned char*>(title.data()), static_cast<int>(title.size()));
    }
    void close() override { closed = true; }
    void topmost(bool enabled) override {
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
        content_ = content;
        if (!canFocus(focus_)) focus_ = -1;
        if (!canFocus(pressed_)) pressed_ = -1;
        XSetWindowBackground(display, handle, color(content.background).pixel);
        paint();
    }
    void focus(int i) override { if (canFocus(i)) { focus_ = i; paint(); } }
    void event(XEvent& e) {
        switch (e.type) {
        case Expose: if (!e.xexpose.count) paint(); break;
        case ConfigureNotify: width_ = e.xconfigure.width; paint(); break;
        case ButtonPress:
            if (e.xbutton.button == Button1) {
                pressed_ = hit(e.xbutton.x, e.xbutton.y);
                focus(pressed_);
            }
            break;
        case ButtonRelease:
            if (e.xbutton.button == Button1) {
                int clicked = pressed_;
                pressed_ = -1;
                paint();
                if (clicked >= 0 && hit(e.xbutton.x, e.xbutton.y) == clicked && activate) activate(clicked);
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
            } else if ((key == XK_space || key == XK_Return || key == XK_KP_Enter) && canFocus(focus_) && activate) {
                activate(focus_);
            }
            break;
        }
        }
    }
private:
    Content content_;
    int width_, focus_ = -1, pressed_ = -1;
    GC gc_;
    XftDraw* draw_ = nullptr;
    XftFont* font_ = nullptr;
    std::map<std::uint32_t, XftColor> colors_;
    bool canFocus(int i) const {
        return i >= 0 && static_cast<size_t>(i) < content_.items.size() &&
               content_.items[i].button && content_.items[i].enabled;
    }
    int hit(int x, int y) const {
        if (x < content_.padding || x >= width_ - content_.padding) return -1;
        for (size_t i = 0; i < content_.items.size(); ++i) {
            const auto& item = content_.items[i];
            if (y >= item.top && y < item.top + item.height && canFocus(static_cast<int>(i)))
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
    void paint() {
        XClearWindow(display, handle);
        const int x = content_.padding, w = width_ - x * 2;
        if (w < 1) return;
        for (size_t i = 0; i < content_.items.size(); ++i) {
            const auto& item = content_.items[i];
            const bool focused = static_cast<int>(i) == focus_, pressed = static_cast<int>(i) == pressed_;
            XSetForeground(display, gc_, color(pressed ? content_.accent : item.background).pixel);
            XFillRectangle(display, handle, gc_, x, item.top, w, item.height);
            if (item.button) {
                XSetForeground(display, gc_, color(focused ? content_.accent : item.border).pixel);
                XDrawRectangle(display, handle, gc_, x, item.top, w-1, item.height-1);
            }
            if (!font_ || !draw_) continue;
            auto* str = reinterpret_cast<const FcChar8*>(item.text.data());
            int len = static_cast<int>(item.text.size());
            XGlyphInfo ext{};
            XftTextExtentsUtf8(display, font_, str, len, &ext);
            XRectangle clip{static_cast<short>(x), static_cast<short>(item.top),
                            static_cast<unsigned short>(w), static_cast<unsigned short>(item.height)};
            XftDrawSetClipRectangles(draw_, 0, 0, &clip, 1);
            int left = item.button ? std::max(2, (w - ext.xOff) / 2) : 0;
            XftDrawStringUtf8(draw_, &color(item.foreground), font_, x + left,
                item.top + (item.height + font_->ascent - font_->descent) / 2, str, len);
        }
    }
};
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
    XSelectInput(d, handle, StructureNotifyMask | ExposureMask | KeyPressMask | ButtonPressMask | ButtonReleaseMask);
    XMapWindow(d, handle);
    bool shown = false;
    while (!window.closed) {
        XEvent event;
        XNextEvent(d, &event);
        if (event.type == MapNotify && !shown) {
            shown = true;
            if (opened) opened(window);
        }
        if (event.type == ClientMessage && event.xclient.message_type == protocols &&
            static_cast<Atom>(event.xclient.data.l[0]) == deleteWindow) window.close();
        if (event.type == DestroyNotify) { window.handle = 0; window.close(); }
        if (!window.closed) window.event(event);
    }
    return 0;
}
}
