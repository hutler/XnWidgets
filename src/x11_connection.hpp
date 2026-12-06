#pragma once

#include <X11/Xlib.h>
#include <X11/extensions/Xrender.h>

namespace xn::desktop {
inline Display* openX11Connection() {
    auto* display=XOpenDisplay(nullptr);
    if (display) {
        // Xlib runs extension close hooks in reverse registration order.
        // Xft must release cached glyphs while XRender's display state is still alive.
        int eventBase=0,errorBase=0;
        XRenderQueryExtension(display,&eventBase,&errorBase);
    }
    return display;
}
}
