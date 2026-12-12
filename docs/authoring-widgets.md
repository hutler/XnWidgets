# Add a widget or editor extension

Start with a composition of existing controls. When a feature has its own editing rules, file format or dependencies, put it in an optional target that the application links explicitly. A shared native primitive belongs in the core when it needs window, focus, layout or input support across hosts. Keep dependencies such as image decoders and serialization libraries local to the target that uses them.

Check that a tool using only forms and docking still builds independently. CI runs this configuration on all three platforms.

## Keep optional controls out of simple forms

Put each optional control family behind an out-of-line factory. The [row factories](../src/collection_view.cpp) and [tile factory](../src/tile_view.cpp) reference their own native adapters. The host calls through a private interface and creates an independent control for each mount. Keep the concrete types and their destructors out of the host. A single unconditional reference can pull the entire adapter into every application.

Link applications to `xn_ui` or `xn_workspace`. Use `xn_ui_model` for headless tests or a static library that prepares widget descriptions. CMake supplies headless factories only when the final binary does not use a native form host. A tool linking both the model and the workspace gets native factories regardless of their order. Use the CMake targets so this selection propagates through dependencies.

With examples and testing enabled, run `ctest -C Release -R "tile_link_footprint|mixed_collections" -V` in the build directory. Use Xvfb on headless Linux. The first test checks archive members in ordinary static builds and logs executable sizes. Unity builds and LTO can obscure member names. The second test mounts two copies of a form with both families and checks selection and updates.

| Executable | Row collections | Asset tiles |
| --- | --- | --- |
| `XnBasic` | Absent | Absent |
| `XnGallery` | Present | Absent |
| `XnContentBrowser` | Absent | Present |
| `xn_mixed_collections_test` | Present | Present |

```sh
cmake -S . -B plain-build -DBUILD_TESTING=OFF -DXN_BUILD_EXAMPLES=OFF -DXN_BUILD_SKINS=OFF -DXN_BUILD_NODE_JSON=OFF -DXN_BUILD_I18N_JSON=OFF
cmake --build plain-build --config Release --target xn_ui xn_workspace
```

| What the application needs | Starting point | First check |
| --- | --- | --- |
| A reusable combination of existing form controls | A function returning `xn::ui::Widget` | Instantiate it twice with different IDs |
| A new form primitive with native focus, layout and value access | Follow an existing primitive such as the slider from declaration to native input | Build the widget model and run the native control test |
| A custom interactive drawing, such as a curve editor | An optional library exporting a `xn::dock::Surface` | Send a press, move, release and cancellation directly to `surface.onInput` |

## Measure an extension

Build Release with examples and tests, then run `ctest --test-dir build -C Release -R '^extension_footprint$' -V --no-tests=error`. The test uses link maps and needs no display. Each GitHub Actions job also publishes the table from `build/Release-footprint.md` in its summary.

All variants compile the same counter. One links only `xn_ui`, another links all candidate archives without using them, and each remaining variant calls one extension. The check rejects unexpected archive members and requires evidence that each positive control really pulled in its module. An archive mentioned only on a link line contributes no objects. The byte delta includes the probe's caller and any newly linked runtime code. Compare variants within one build because compiler, architecture and runtime all affect size. Unity builds and link-time optimization can erase member identities, so use ordinary static builds.

To register an optional static target named `xn_meter`, add it to `probes` in [probes.cmake](../tests/footprint/probes.cmake) and create `tests/footprint/xn_meter.cpp`. Exercise a representative out-of-line function with an observable result. For example, the [curve probe](../tests/footprint/xn_curves.cpp) evaluates one point.

```cpp
#include "xn/extensions/curves.hpp"
namespace { volatile double sample = xn::curves::Cubic{}.valueAt(0.25); }
```

Reconfigure CMake, build all targets and rerun the test. A new row should identify the archive and object. In Release the unused variant must also match the counter's byte size in the same build. The probes only participate in test builds. If a probe uses another extension, allow that dependency only for the corresponding probe in [check.cmake](../tests/footprint/check.cmake). For example, palette search uses the command catalog. The catalog probe still rejects any palette objects.

## Compose a form widget

A caption and a bounded numeric field can be an ordinary function in the consuming application. The returned tree participates in form layout and theming. The caller supplies the ID and owns the edited value.

```cpp
#include <xn/ui.hpp>
xn::ui::Widget labeledGain(xn::ui::Id field, double value) {
    return xn::ui::row({xn::ui::label(L"Gain"),
                        xn::ui::numberField(field, value, {0, 100, 1})});
}
```

In the form's `onChange`, check the field ID and read `view.number(field)`. Use a separate ID for each mounted instance. Desktop forms support nested containers, property rows, tree and table views, text editors and asset tiles in a window or dock panel. Put a `scrollArea` inside each `tabs` page to give it its own vertical position. Hidden pages retain their values. `FormView::setSelectedIndex` selects a page silently and `focus(id)` reveals its editor. [Settings example](../examples/settings.cpp) [Public widget factories and readback](../include/xn/ui.hpp)

## Add a native form primitive

1. Define the public factory and value semantics in `include/xn/ui.hpp`. Add a `ui::Type` in `include/xn/theme.hpp` if the new primitive needs its own behavior. Build the description in `src/ui.cpp`. Validate ranges there so callers and backends agree on the initial value.
2. Trace the closest existing control through mounting, minimum size, arrangement, keyboard focus, notifications and `FormView` readback. On Windows, search for `Type::slider` in `src/ui_win32.cpp` and `src/control_win32.cpp`. Handle theme changes and use logical sizes. If the primitive supports application-initiated writes, document whether these notify observers.
3. Implement each advertised backend. On Linux and macOS, form validation and measurement are in `src/ui_desktop.cpp`; the native presentations are in `src/desktop_x11.cpp` and `src/desktop_macos.mm`. Update the support table when the widget works through the public entry point.
4. Add a model check for invalid or boundary inputs and a native interaction check for the new behavior. For a Windows slider the existing pair is `widget_model` and `slider_windows`. Check two instances, focus/keyboard input, DPI and a programmatic update. [Model tests](../tests/widget_model.cpp) · [Native slider test](../tests/slider_win32.cpp)

## Build an optional surface extension

1. Put public C++17 types in `include/xn/extensions/<name>.hpp` and implementation in `extensions/<name>/`. Keep persistent values in the model and transient selection or drag state in the editor. Expose a `surface()` method. Keep the editor at the same address for as long as its callbacks are registered.
2. Draw in panel-local logical pixels using the supplied `Canvas` and `ui::Palette`. Draw from current model and preview state. Use the same coordinates for hit testing. Tiny or zero viewports can occur during layout.
3. In `onInput`, return true for handled input to request repaint. For a drag, remember its starting value, update a preview on move, commit once on release, and discard the preview on Escape or `InputKind::cancel`. The application can record the completed edit in its document history. External changes can request a repaint via `workspace.repaint()`. [Drawing and input contract](../include/xn/surface.hpp)
4. Give the module its own target. This CMake declaration builds an example module named `meter`.

```cmake
add_library(xn_meter STATIC EXCLUDE_FROM_ALL extensions/meter/editor.cpp)
target_link_libraries(xn_meter PUBLIC xn_surface)
# In the consuming application:
target_link_libraries(my_tool PRIVATE xn_workspace xn_meter)
```

5. Mount an existing extension through the public workspace API. This application opens a timeline with one track.

```cpp
#include <xn/dock.hpp>
#include <xn/extensions/sequencer.hpp>

int main() {
    xn::sequencer::Sequence sequence(0, 100);
    sequence.addTrack(L"Track");
    xn::sequencer::Editor editor(sequence);
    xn::dock::Workspace workspace(L"Animation");
    if (!workspace.addPanel({1, L"Timeline", editor.surface()})) return 1;
    return workspace.run();
}
```

Link this example with `xn_workspace` and `xn_sequencer`. The optional target builds when a consumer links it. Surface painting and basic pointer/keyboard input run on Windows, Linux/X11 and macOS. Set `Surface::contextMenu` to return the commands for the clicked logical coordinates. Each desktop backend invokes the selected action and repaints the surface. An empty action callback disables its item.

6. Exercise a committed edit and a cancelled edit through the public surface callbacks. Verify the model after each, including callback count. Then mount the same editor in a workspace, float it and redock it. Run the tests on each backend listed in the module's documentation.

```sh
cmake -S . -B build -DBUILD_TESTING=ON -DXN_BUILD_EXAMPLES=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release -R "widget_model|slider_windows|sequencer|native_viewport" --output-on-failure
```

On headless Linux prefix the CTest command with `xvfb-run -a`. [Sequencer implementation](../extensions/sequencer/sequencer.cpp) · [Gesture tests](../tests/sequencer.cpp)
