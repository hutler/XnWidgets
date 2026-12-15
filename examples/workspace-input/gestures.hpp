#pragma once
#include <xn/surface.hpp>

namespace demo {
struct CanvasTools {
    int radius=24, zoom=100, x=0, y=0;
    bool panning=false;
    int lastX=0,lastY=0;

    bool keyboard(const xn::dock::KeyboardEvent& e) {
        using namespace xn::dock;
        using K=KeyboardKind;
        if (e.kind==K::focusOut || ((e.kind==K::cancel || e.kind==K::release) && e.key==Key::space)) {
            bool redraw=panning;
            panning=false;
            return redraw;
        }
        if ((e.kind!=K::press && e.kind!=K::repeat) || e.ctrl || e.meta || e.alt) return false;
        switch (e.position) {
        case Key::leftBracket: radius=(std::max)(2,radius-2); break;
        case Key::rightBracket: radius=(std::min)(80,radius+2); break;
        case Key::minus: case Key::keypadSubtract: zoom=(std::max)(25,zoom-5); break;
        case Key::equal: case Key::keypadAdd: zoom=(std::min)(300,zoom+5); break;
        default: return false;
        }
        return true;
    }

    bool pointer(const xn::dock::SurfaceInput& e) {
        using namespace xn::dock;
        if ((e.kind==InputKind::down || e.kind==InputKind::doubleClick) && e.button==MouseButton::primary) {
            panning=e.spaceDown;
            lastX=e.x;
            lastY=e.y;
            return panning;
        }
        if (!panning) return false;
        if (e.kind==InputKind::move) {
            x+=e.x-lastX;
            y+=e.y-lastY;
            lastX=e.x;
            lastY=e.y;
        } else if (e.kind==InputKind::cancel || (e.kind==InputKind::up && e.button==MouseButton::primary)) {
            panning=false;
        } else return false;
        return true;
    }
};
}
