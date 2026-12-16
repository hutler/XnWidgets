# Repaint one docked or floating canvas

Link `xn_workspace`. Register a [Surface](../include/xn/surface.hpp) with a stable panel ID. Call [Workspace::repaint](../include/xn/dock.hpp) on the UI thread during `run()`. The backend schedules painting and may combine requests.

| Call | Scope |
| --- | --- |
| `workspace.repaint(7, {x, y, w, h})` | A rectangle inside surface 7 |
| `workspace.repaint(7, x, y, w, h)` | The same rectangle, as four integers |
| `workspace.repaint(7)` | The visible body of surface 7 |
| `workspace.repaint()` | All windows, for example after a theme change |

The targeted overloads return `true` when the request is accepted. They return `false` outside the running workspace, for an unknown ID, a hidden or inactive tab, an empty intersection or a panel backed by a form or native viewport. Those controls have their own drawing lifecycle. Retain your model even if a request fails. Showing the panel again repaints its current state.

## Move a marker

Use the same logical units as `SurfaceInput::x` and `y`. The origin is the top left of the canvas below the tabs. The backend clips the request to the panel and rounds physical edges outward at fractional scale. Do not add a tab offset or multiply by DPI.

```cpp
// app and the marker outlive the callbacks.
using namespace xn::dock;
SurfaceRect marker{20, 20, 12, 12};
Surface surface;
surface.onInput = [&](const SurfaceInput& e) {
    if (e.kind != InputKind::move) return false;
    auto old = marker;
    marker.x = e.x - 6;
    marker.y = e.y - 6;
    app.repaint(7, old);
    app.repaint(7, marker);
    return true;
};
surface.paint = [&](Canvas& c, int w, int h, const xn::ui::Palette& p) {
    auto r = c.dirtyRect().value_or(SurfaceRect{0, 0, w, h});
    c.fill(r.x, r.y, r.width, r.height, p.surface);
    c.fill(marker.x, marker.y, marker.width, marker.height, p.accent);
};
app.addPanel({7, L"Marker", std::move(surface)});
```

Returning `true` from `onInput` consumes the event and requests a repaint of that surface. A successful targeted request for the same panel inside the callback takes precedence. If another panel reflects the edit, repaint it explicitly. Invalidate the old and new positions including any stroke, shadow or antialiasing fringe.

The paint callback always receives the **full** logical canvas size. Drawing is clipped by the backend. Use `dirtyRect()` to skip expensive objects outside the update. It is a conservative bounding box that can include gaps between requests or cover the whole canvas after a resize, an exposure or a layout change. A custom canvas can return `std::nullopt`, in which case draw the entire scene.

## Verify in XnRepaint

Build [XnRepaint](../examples/repaint.cpp) and move the mouse over one panel. Its marker shows the paint count and the size of the update in logical units. The other counter stays put. Cross the divider to switch panels. See [the marker implementation](../examples/repaint.hpp) for a grid that skips untouched cells.

```sh
cmake --build build --config Release --target XnRepaint xn_surface_damage_test xn_workspace_repaint_test
ctest --test-dir build -C Release -R "surface_damage|workspace_repaint" --output-on-failure
```

On a headless Linux machine run CTest under Xvfb. With `xvfb-run` and `xrdb` installed, the fractional test creates its own virtual display. The Windows test sends DPI changes to a private test window. Both exercise 125%, 150% and 175%. AppKit uses the current backing scale. The geometry test checks fractional boundaries on every platform.
