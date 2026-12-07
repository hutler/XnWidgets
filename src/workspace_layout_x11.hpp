#pragma once

#include "dock_layout_file.hpp"
#include <X11/Xlib.h>
#include <optional>

namespace xn::dock::detail {
// The last normal client rectangle remains available while the WM maximizes the window.
struct X11FrameState {
    Rect normal{};
    std::optional<WindowFrame> hidden;
};
class X11Placement {
public:
    explicit X11Placement(Display* display);
    Rect workAt(Point screenPoint) const;
    void positionFloat(::Window window, X11FrameState& state, Point p, int dpi, bool mapped) const;
    void rememberNormal(::Window window, X11FrameState& state) const;
    std::optional<WindowFrame> capture(::Window window, const X11FrameState& state, int dpi) const;
    bool position(::Window window, X11FrameState& state, const WindowFrame& frame, int dpi, bool mapped) const;
private:
    Display* display_;
    Atom state_, horizontal_, vertical_, workArea_, desktop_;
    struct Monitor { std::string name; Rect work; };
    std::vector<Monitor> monitors() const;
    std::optional<Rect> geometry(::Window window) const;
    bool maximized(::Window window) const;
};
}
