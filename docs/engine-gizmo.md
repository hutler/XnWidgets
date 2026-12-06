# Embed a transform manipulator in an engine viewport

`xn_gizmo` is a C++17 library for picking, drawing and dragging translation, rotation and scale handles. The engine supplies a world-space frame and pointer ray. The result is a world-space edit around the supplied pivot. The engine owns its camera, renderer, selection, scene graph and undo history.

## Link the utility

When XnWidgets is already in your build, link `xn_gizmo`. An engine can also configure just this directory. The standalone build uses the C++ standard library and runs on a headless machine.

```cmake
add_subdirectory(external/XnWidgets/extensions/gizmo xn-gizmo)
target_link_libraries(my_editor PRIVATE xn_gizmo)
```

Include `<xn/extensions/gizmo.hpp>`. Keep one `xn::gizmo::Manipulator` per independently interactive viewport. The public header contains the complete contract. [Header](../include/xn/extensions/gizmo.hpp)

## Draw and pick in the same coordinates

1. Set `Frame::pivot` to the selection's world-space pivot. For world axes, use the default frame. For local axes, supply the object's three orthonormal world-space directions. Remove scale from the basis supplied for picking.
2. Set `Frame::size` to the desired handle length in world units. For a perspective camera with vertical field of view `fovY`, a length of `n` pixels at forward depth `z` corresponds to `2 * z * tan(fovY/2) * n / viewportHeight`. For an orthographic camera use `n * visibleWorldHeight / viewportHeight`. Measure both pixel lengths in the same units; suppress drawing and picking when the pivot falls outside the camera's valid depth range.
3. Call `buildLines(mode, frame, lines)` with a reusable `std::vector<Line>`. Draw the returned world-space segments over the scene with your renderer. Each line identifies its X, Y or Z axis. For hover use `hitTest(mode, frame, ray)`; during a drag highlight `activeAxis()`. Drawing and picking use the same frame.
4. Generate the pointer ray with the engine's existing picking code. Ray directions may be unnormalized. For a perspective view the origin is typically the camera, while in an orthographic view the ray origin moves with the cursor. In a docked `NativePanel`, use the current drawable dimensions and panel-local pointer coordinates. [Native viewport contract](native-viewport.md)

## Apply one document edit per drag

| Input | Call | Action in the editor |
| --- | --- | --- |
| Primary press | `begin(mode, frame, ray, step)` | On success, capture the pointer and remember the selected ID and its initial world transform. A miss passes through to scene picking. |
| Pointer move | `update(ray)` | Apply each returned delta to the initial transform to draw a preview. An unusable ray leaves the preceding preview valid. |
| Primary release | `update(releaseRay)`, then `finish()` | A returned delta commits once. A click or a return to the starting value gives an empty result. Clear the preview and release capture. |
| Escape, lost capture, hidden viewport or selection change | `cancel()` | Discard the preview, or restore the original transform if the engine used live updates. Release capture. |

`Delta::amount` is a distance for translation, signed right-handed radians for rotation and a factor for scale. Rotation can accumulate multiple turns. A positive `step` snaps in the same units; scale increments start at factor 1. Scale has a minimum factor of 0.001. Nearly end-on axial handles and edge-on rotation planes cannot establish a stable constraint from that ray.

A column-vector engine can apply an edit by transforming its initial three world basis columns with `applyToVector` and its world origin with `applyToPoint`. Convert the resulting world transform to the object's parent space before writing a local transform. For example, a consumer with its own affine representation can implement the entire adapter as follows.

```cpp
#include <xn/extensions/gizmo.hpp>

struct WorldTransform {
    std::array<xn::gizmo::Vec3, 3> basis;
    xn::gizmo::Vec3 origin;
};

WorldTransform applyEdit(WorldTransform start, const xn::gizmo::Delta& delta) {
    for (auto& column : start.basis) column = delta.applyToVector(column);
    start.origin = delta.applyToPoint(start.origin);
    return start;
}
```

The same delta can transform several initial world transforms around a shared pivot. For engines storing only position, quaternion and scale, local-axis scaling maps naturally to scale components. World-axis nonuniform scaling of a rotated object can introduce shear; choose the modes supported by the engine's transform representation.

## Try it

Run `XnGizmo`. Choose **Move**, **Rotate** or **Scale** with the toolbar or W/E/R, then drag an axis or ring. **L** switches between world and object axes. **S** enables snapping at 0.25 world units, 15 degrees or 0.1 scale increments. Escape cancels the gesture. Ctrl+Z and Ctrl+Y undo and redo a completed edit; on macOS Command also works. The example uses its own perspective camera and a wireframe box. [Interactive example](../examples/gizmo.cpp)

```sh
cmake -S extensions/gizmo -B build-gizmo -DBUILD_TESTING=ON
cmake --build build-gizmo --config Release
ctest --test-dir build-gizmo -C Release --output-on-failure --no-tests=error
```

The tests cover orthographic and perspective rays, local axes, signed multi-turn rotations, snapping, pivoted transforms, cancellation, misses and degenerate input. [Contract tests](../tests/gizmo.cpp)
