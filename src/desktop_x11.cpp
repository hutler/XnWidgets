#include "desktop_host.hpp"
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <algorithm>

namespace xn::desktop {
namespace {
class X11Window final : public Window {
public:
    Display* display;
    ::Window handle;
    bool closed = false;
    X11Window(Display* d, ::Window w) : display(d), handle(w) {}
    void setTitle(const std::string& title) override {
        XStoreName(display, handle, title.c_str());
        XChangeProperty(display, handle, XInternAtom(display, "_NET_WM_NAME", False),
            XInternAtom(display, "UTF8_STRING", False), 8, PropModeReplace,
            reinterpret_cast<const unsigned char*>(title.data()), static_cast<int>(title.size()));
    }
    void close() override { closed = true; }
};
}

int open(const std::string& title, int width, int height, const std::function<void(Window&)>& opened) {
    Display* d = XOpenDisplay(nullptr);
    if (!d) return 1;
    const int screen = DefaultScreen(d);
    auto handle = XCreateSimpleWindow(d, RootWindow(d, screen), 0, 0, std::max(1, width),
        std::max(1, height), 0, BlackPixel(d, screen), WhitePixel(d, screen));
    X11Window window(d, handle);
    window.setTitle(title);
    Atom protocols = XInternAtom(d, "WM_PROTOCOLS", False);
    Atom deleteWindow = XInternAtom(d, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(d, handle, &deleteWindow, 1);
    XSelectInput(d, handle, StructureNotifyMask | ExposureMask);
    XMapWindow(d, handle);
    while (!window.closed) {
        XEvent event;
        XNextEvent(d, &event);
        if (event.type == MapNotify && opened) opened(window);
        if (event.type == ClientMessage && event.xclient.message_type == protocols &&
            static_cast<Atom>(event.xclient.data.l[0]) == deleteWindow) window.close();
        if (event.type == DestroyNotify) { handle = 0; window.close(); }
    }
    if (handle) XDestroyWindow(d, handle);
    XCloseDisplay(d);
    return 0;
}
}
