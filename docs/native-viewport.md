# Embed a native renderer

Link `xn_workspace` and include `<xn/dock.hpp>`. Keep the renderer alive until `run()` returns. The framework creates a child for each native panel on the workspace UI thread. The application owns the graphics device and swap chain.

```cpp
xn::dock::Workspace workspace(L"Editor");
xn::dock::NativePanel viewport;
viewport.onCreate = [&](const xn::dock::NativeViewport& s) { renderer.attach(s.handle); };
viewport.onChange = [&](const xn::dock::NativeViewport& s) {
    if (s.width > 0 && s.height > 0) renderer.resize(s.width, s.height);
};
viewport.onFrame = [&](const xn::dock::NativeViewport& s) { renderer.draw(s.width, s.height); };
viewport.onDestroy = [&](xn::dock::NativeHandle) { renderer.detach(); };
if (!workspace.addPanel({1, L"Viewport", viewport})) return 1;
xn::dock::WorkspaceEvents events;
events.frameIntervalMs = 16;
events.onTick = [&] { streaming.pump(); };
return workspace.run({{1}}, events);
```

| Backend | Borrowed render target | Size and scale |
| --- | --- | --- |
| Win32 | `static_cast<HWND>(handle.view)` | Physical client pixels and window DPI divided by 96 |
| Linux/X11 | `static_cast<Display*>(handle.display)` and `static_cast<Window>(handle.xid)` | X drawable pixels and the Xft DPI setting when available |
| macOS/AppKit | `(__bridge NSView*)handle.view` | Backing pixels and the window backing scale |

Creation can precede the first nonempty layout. Allocate size-dependent buffers when dimensions become positive. `onChange` reports changes to size, scale or visibility. Multiple resize events can coalesce. A detached or redocked panel keeps the same child and may acquire a different parent. Stop presenting and release graphics resources in `onDestroy`, while the child is still valid. The workspace destroys the native child after this callback.

`onTick` runs before panel frames and continues when all native panels are hidden. `onFrame` runs for active, shown, non-minimized panels with a positive drawable size. Covering a window with another application does not imply that it is hidden. Callbacks run serially on the UI thread. Requested intervals are best effort.

On X11 and AppKit the workspace processes pending input between frames even when the previous frame exceeded `frameIntervalMs`. The UI thread still has to wait for each callback to return. Keep long loading and decoding work off this thread.

Windows, Linux/X11 and macOS host native panels, painted surfaces and forms. All three support tab groups, splits, float/redock, View menus, show/hide, reset and layout-file persistence. Call `Workspace::requestClose()` for an application-wide exit. [Contract test](../tests/native_viewport.cpp)
