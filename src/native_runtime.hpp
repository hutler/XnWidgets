#pragma once

#include "xn/native_panel.hpp"

namespace xn::dock::detail {
struct NativeRuntime {
    NativePanel* callbacks = nullptr;
    NativeViewport state{};
    void create(NativePanel& panel, NativeViewport initial) {
        callbacks = &panel;
        state = initial;
        if (panel.onCreate) panel.onCreate(state);
    }
    void update(NativeViewport next) {
        if (!callbacks || (state.width == next.width && state.height == next.height &&
            state.scale == next.scale && state.visible == next.visible)) return;
        state = next;
        if (callbacks->onChange) callbacks->onChange(state);
    }
    void frame() {
        if (callbacks && state.visible && callbacks->onFrame) callbacks->onFrame(state);
    }
    void destroy() {
        auto* panel = callbacks;
        callbacks = nullptr;
        if (panel && panel->onDestroy) panel->onDestroy(state.handle);
        state = {};
    }
};
}
