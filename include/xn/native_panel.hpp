#pragma once

#include <cstdint>
#include <functional>

namespace xn::dock {
enum class NativeBackend { win32, x11, appKit };
struct NativeHandle {
    NativeBackend backend{};
    void* view = nullptr;       // HWND on Windows or NSView* on macOS, borrowed.
    void* display = nullptr;    // Borrowed Display* on X11.
    std::uintptr_t xid = 0;     // Child Window on X11.
};
struct NativeViewport {
    NativeHandle handle;
    int width = 0, height = 0;  // Actual drawable client size in physical pixels.
    double scale = 1;
    bool visible = false;       // Active, shown, non-minimized and nonempty.
};
struct NativePanel {
    // All callbacks run on the UI thread. The child survives hiding, floating and redocking.
    // Release GPU resources in onDestroy while the handle is still valid. The workspace owns it.
    std::function<void(const NativeViewport&)> onCreate, onChange, onFrame;
    std::function<void(NativeHandle)> onDestroy;
};
}
