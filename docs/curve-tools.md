# Curve Studio

`XnCurveStudio` runs on Windows, Linux/X11 and macOS. Its three dockable panels demonstrate independent C++17 libraries. Each links only `xn_surface`. The demo links `xn_workspace` and uses `xn_history` to share Undo and Redo across panels.

| Target and header | Try it in the demo | Application data |
| --- | --- | --- |
| `xn_curves` · `<xn/extensions/curves.hpp>` | Drag either tangent handle or click one of four presets. Tab switches handles. Arrow keys nudge by 0.01, Shift by 0.1. | A single cubic easing segment with endpoints (0,0) and (1,1). Handle x is in [0,1], y in [−0.5,1.5]. `valueAt(time)` solves for y at the requested x. |
| `xn_gradient` · `<xn/extensions/gradient.hpp>` | Double-click the color band to insert a stop. Drag its marker to move it. Select a marker and drag an R/G/B/A channel to change its color or opacity. Delete removes an interior stop. | Stops carry stable IDs. The two endpoints retain their positions. `sample(t)` interpolates RGB channels and opacity between neighboring stops. |
| `xn_range_slider` · `<xn/extensions/range_slider.hpp>` | Drag either edge to zoom or the middle to pan. Double-click to show the full range. The preview samples the gradient through the easing curve over the chosen interval. | A normalized interval with a minimum span of 0.01. `displayed()` includes the live drag preview. |

During a drag, Escape cancels. Release commits one edit. Ctrl+Z and Ctrl+Y undo and redo in the demo. On macOS the same commands also accept Command.

To try layout persistence, drag a divider, float the Gradient panel, move its window and close the main window. Reopen Curve Studio to restore that arrangement. The demo saves `XnWidgets/CurveStudio/layout.xndock` under Local AppData on Windows, Application Support on macOS, or `$XDG_STATE_HOME` (default `~/.local/state`) on Linux. Curve and color values are session data.

```cpp
#include <xn/dock.hpp>
#include <xn/extensions/curves.hpp>

int main() {
    xn::curves::Editor curve(xn::curves::Cubic::preset(xn::curves::Preset::easeOut));
    xn::dock::Workspace workspace(L"Animation");
    if (!workspace.addPanel({1, L"Easing", curve.surface()})) return 1;
    return workspace.run();
}
```

Link this program with `xn_workspace` and `xn_curves`. Keep the editor alive at its original address while the workspace uses its callbacks. Read `value()` for the committed model. Load edits silently with `setValue()` and request a workspace repaint after external changes. Assign `onEdit(before, after)` to update the application document. The demo shows the same pattern for a gradient and a range slider. [Complete application](../examples/curve_studio.cpp) · [Model and gesture tests](../tests/curve_tools.cpp)

The interaction references were the cubic Bézier widget discussed in Dear ImGui and the gradient and zoom controls in ImGuizmo. XnWidgets implements these controls using its own canvas, input and palette APIs. [Bézier widget discussion](https://github.com/ocornut/imgui/issues/786) · [ImGuizmo components](https://github.com/CedricGuillemet/ImGuizmo/tree/master/src)
