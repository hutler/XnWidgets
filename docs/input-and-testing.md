# Editing, input and rendering

Start **XnShowcase** and search for **Input Lab**. Click the canvas, hold A, then click the other panel in the standalone demo. The canvas reports repeats and forgets held keys when focus moves. Drag local files over either panel. The sample displays paths without opening them. See [the surface](../examples/input_lab.hpp) and [the receiving form](../examples/input_lab.cpp).

## Upgrade from 0.62 to 0.63

Rebuild applications, extensions and C++ plugins together. `XN_ABI_REVISION` is **5**. The transfer callback attached to `TableModel` now returns the full validation result across the module boundary. Existing `table_tools::enable`, `commit` and `onPaste` source signatures are unchanged. Link `xn_testing` and `xn_table_tools` to [test TSV through a mounted table](table-tools.md#test-a-mounted-table-without-a-clipboard).

## Upgrade from 0.58 to 0.59

Rebuild applications and C++ plugins together. `XN_ABI_REVISION` is **4**. Existing canvas implementations inherit a default `dirtyRect()` that returns no bounds. A handled pointer event automatically refreshes the receiving surface. If the event also changes another surface, [request its repaint by panel ID](surface-repaint.md). The no-argument `Workspace::repaint()` still refreshes the workspace.

## Upgrade from 0.57 to 0.58

Rebuild applications and C++ plugins together. `XN_ABI_REVISION` is **3**. `TableModel` gained an optional transfer binding. Existing tables keep standard row selection. Link `xn_table_tools` and [enable ranges](table-tools.md) for clipboard support.

## Upgrade from 0.56 to 0.57

Rebuild applications and C++ plugins together. `XN_ABI_REVISION` is **2** because `Widget` now stores optional tree actions and `FormView` exposes a mounted tree. The three-argument `treeView` keeps the single-selection behavior. To enable editing and group moves, supply stable positive IDs and [pass TreeOptions](tree-view.md).

## Upgrade from 0.52 to 0.53

Rebuild the application and any C++ plugins that share XnWidgets structures. Fields were appended to `WorkspaceEvents`, `SurfaceInput` and `KeyboardEvent`. Existing short aggregate initializers and key values remain valid after recompilation. If you have local patches for file routing or key translation, remove them before building against the public API.

Include [xn/version.hpp](../include/xn/version.hpp) to read `XN_VERSION_MAJOR`, `XN_VERSION_MINOR`, `XN_VERSION_PATCH` and `XN_ABI_REVISION`. The C++ constants are `xn::version::major`, `minor`, `patch` and `abiRevision`. Revision **1** is the first tracked ABI. Earlier headers have no marker. Check the revision separately from the release number and also verify compiler, architecture, standard library, CRT and build settings at the application boundary.

The [standalone consumer](../examples/workspace-input) links only `xn_workspace`. Build from the repository root or copy the example directory elsewhere and pass `-DXNWIDGETS_SOURCE=/path/to/XnWidgets` when configuring.

```sh
cmake -S examples/workspace-input -B input-build -DCMAKE_BUILD_TYPE=Release
cmake --build input-build --config Release --target WorkspaceInput
```

Run `input-build/Release/WorkspaceInput.exe --check` on Windows or `./input-build/WorkspaceInput --check` with a single-config generator on Linux or macOS. This opens a window, floats the Paths panel, docks it again and exits. On a headless Linux machine use `xvfb-run -a`. Omit `--check` for interactive use.

## Edit a virtual table

Link `xn_ui` or `xn_workspace`. In **XnGallery**, open **Коллекции** and double-click a document name or press F2. Submit a blank name, correct it and press Tab to edit the status. Shift+Tab goes back. Enter commits. Escape cancels the current draft. Tab leaves the table after the last editable column of the current row. Moving focus away discards an unfinished draft.

```cpp
#include <xn/ui.hpp>
#include <map>

auto names = std::make_shared<std::map<int,std::wstring>>();
(*names)[42] = L"Crate";
auto model = xn::ui::TableModel::keyed({{L"Name", 200}},
    {{42}, [names](int key, int) { return names->at(key); }});
auto cells = std::make_shared<xn::ui::TableCells>();
cells->describe = [](int, int) {
    xn::ui::TableCell cell;
    cell.kind = xn::ui::CellKind::text;
    cell.tooltip = L"Double-click to rename";
    return cell;
};
cells->commit = [names](int key, int, const std::wstring& draft) -> std::wstring {
    if (draft.empty()) return L"Enter a name";
    names->at(key) = draft;
    return {};
};
model.cells = cells;
auto table = xn::ui::tableView(1, std::move(model), 0);
```

- The model owns display order. The application owns the data. Use a keyed model with positive unique IDs. `setTableRows` preserves cell callbacks and resolves the editing row by ID. Removing its key cancels the edit.
- Keep `describe` inexpensive and free of side effects. It can run during painting, hit testing and Tab navigation. `foreground` and `background` are optional RGB overrides. Selection has its own colors.
- The default kind is `readOnly`. A `text` draft is a string. A `number` accepts a finite decimal value with a dot. A `check` uses `L"0"` or `L"1"`. For `choice`, supply unique `options` and return the displayed string from the cell callback.
- Return an empty string after updating application data. Any other result is displayed as an error and leaves the current draft open. Only one editor is active per table. [The gallery](../examples/gallery.cpp) keeps changes to 100,000 rows in a sparse map.

## Add tab icons

Reuse one immutable `std::shared_ptr<const xn::ui::Icon>` in both places. The optional final member preserves existing aggregate initializers.

```cpp
form.content = xn::ui::tabs(10, {{L"General", general, icon}, {L"Style", style}});
workspace.addPanel({1, L"Settings", std::move(form), icon});
```

The dock header reserves the close target before placing the icon and caption. A very narrow tab can omit the icon. See [Settings](../examples/settings.cpp) and [Showcase](../examples/showcase/showcase.cpp).

## Handle keys and committed text

Attach `onKeyboard` to a `xn::dock::Surface`. Workspace shortcuts have priority. Ordinary input goes to the focused native field or the focused surface. A surface receives `press`, zero or more `repeat` events and one `release` or `cancel` per held physical code. Focus loss ends held keys before `focusOut`. Treat `physical` as a platform-local identifier. Keep text input separate from shortcut decisions.

```cpp
surface.onKeyboard = [&](const xn::dock::KeyboardEvent& e) {
    using K = xn::dock::KeyboardKind;
    if (e.kind == K::text) buffer += e.text;
    else if (e.kind == K::press) held.insert(e.physical);
    else if (e.kind == K::release || e.kind == K::cancel) held.erase(e.physical);
    return true;
};
```

Returning true requests a repaint and consumes the legacy key notification. Returning false passes a mapped press or repeat to `onInput`. Committed text is delivered independently. Modifier flags include Ctrl, Shift, Alt and Meta. On macOS workspace shortcuts also accept Command.

### Bind a physical key and pan with Space

Use `e.position` for the physical positions of the US [ and ] keys, minus, equals, keypad add/subtract and Space. Unsupported positions return `Key::none`. For instance, the key to the right of P can send the Russian character х while `position` stays `Key::leftBracket`. X11 uses XKB key names when available. `e.key` is the backend's logical binding, which may be normalized for shortcuts. Use `e.text` for committed characters. Keep raw `e.physical` codes local to a device.

```cpp
using namespace xn::dock;
surface.onKeyboard = [&](const KeyboardEvent& e) {
    if (e.kind != KeyboardKind::press || e.position != Key::leftBracket) return false;
    shrinkBrush();
    return true;
};
```

[CanvasTools](../examples/workspace-input/gestures.hpp) handles repeats, zoom and panning. A primary press or double-click samples `spaceDown` even if another field received the original Space press. Return true to capture the pointer. The button stays `MouseButton::primary`. Finish panning on primary up, pointer cancel, Space release/cancel or focus loss. A surface inheriting Space this way may see its release without a preceding keyboard press.

In **XnInputLab**, click the canvas and try [ and ] in English and Russian. Try - and + on the main keyboard and the numeric keypad. Type in Paths and check that the size remains unchanged. Hold Space there, drag on the canvas, then release outside. Repeat while switching windows. A subsequent plain click should leave the drawing in place.

## Accept external files

Assign the same signature to `Form::onFiles` or `Surface::onFiles`. A handler receives `enter`, optional `move` events, then `leave` or `drop`. Coordinates are local to the receiving form or canvas. A false return on enter rejects the drag until it exits the receiver. A false return on move rejects the current position. Only drop carries paths. Return true from drop after accepting the copy.

```cpp
form.onFiles = [&](const xn::FileEvent& event) {
    if (!allowImport) return false;
    if (event.phase == xn::FilePhase::drop) queueImport(event.paths);
    return true;
};
```

For a [workspace-wide receiver](../examples/workspace-input/main.cpp), set the callback on the events passed to `run`.

```cpp
xn::dock::WorkspaceEvents events;
events.onFiles = [&](const xn::FileEvent& e) {
    if (e.phase == xn::FilePhase::drop) queueImport(e.paths);
    return true;
};
return workspace.run({}, events);
```

The workspace handles tabs, background and panels without a receiver. If a form or canvas declines `enter`, its local gesture ends and the workspace gets an offer. Once accepted, only that receiver can get the drop. A veto on `move` or `drop` never forwards the payload. On a target change, the previous handler gets `leave`. Workspace coordinates are logical client units of the receiving window, including floating hosts. A declined or cancelled drag reads no paths. The original form and canvas hooks still work without a workspace callback.

To check the OS path manually, drag two files with spaces and Cyrillic names from the system file manager onto Canvas, a tab, then the floating Paths panel. Check for one update per drop. Cancel another drag and check that the text stays unchanged. The automated tests use synthetic events and native data objects, separate from this manual test.

Supported formats are Win32 OLE `CF_HDROP` on an STA UI thread, AppKit file URLs and X11 Xdnd `text/uri-list`. X11 accepts a single selection up to 4 MiB and skips nonlocal and malformed URIs. The library never reads file contents. Validate paths and apply application import rules before opening anything.

## Draw an overlay or a shape

`Canvas::overlay` composites straight-alpha `0xAARRGGBB` pixels over the destination. The icon overload calls `rasterFor` with the requested physical size. Reuse an icon across paints. `blit` retains its opaque-image contract. Existing custom canvases may return false for unsupported operations. When overriding the raster overload, expose the icon overload with `using Canvas::overlay;`.

Link `xn_drawing` to use the portable scanline painter. All dimensions use logical pixels. Polygon fill uses the even-odd rule. Spans are clipped to the supplied width and height. Dashes continue across vertices. Joins support bevel, round and miter with a limit of four radii. Caps support butt, round and square.

```cpp
#include <xn/extensions/drawing.hpp>

xn::drawing::Painter pen(canvas, width, height);
pen.ellipse({40, 40}, 22, 16, 0x16796a);
pen.polyline({{4, 4}, {76, 4}, {76, 60}}, {0x61dbac, 2, {6, 3}});
pen.polygon({{2, 20}, {8, 24}, {2, 28}}, 0xffffff);
canvas.overlay(32, 32, 16, 16, *icon);
```

## Test without a window server

For multiple panels, [start a WorkspaceSession](workspace-testing.md) to test focus, commands, floating windows and layout files. Configure with `-DXN_HEADLESS_ONLY=ON` to skip desktop dependencies.

Link `xn_testing` and include `<xn/extensions/testing.hpp>`. A session mounts the portable form implementation. Its `view()` is a real `FormView` for application callbacks and automation. Measurements use logical units and the raster dimensions reflect DPI.

```cpp
xn::ui::Form f;
f.content = xn::ui::column({xn::ui::textField(1, L""), xn::ui::button(2, L"Apply")});
xn::testing::Session session(std::move(f), {320, 140, 96, 8, 14});
session.edit(1, L"abcdefghijklmnop");
auto wide = session.bounds(1);
session.tab();
session.resize({100, 140, 144, 8, 14});
auto narrow = session.bounds(1);
auto pixels = session.snapshot();
assert(wide && narrow && narrow->width < wide->width);
assert(session.clipped(1) && session.focus() == 2 && pixels.width == 150);
```

Use [tree actions](tree-view.md#test-a-mounted-tree) to check selection, rename validation and group drops on the mounted form. `beginCell`, `draft`, `submitCell` and `cancelCell` exercise keyed edits in memory. Use [mounted table actions](table-tools.md#test-a-mounted-table-without-a-clipboard) to select, copy and paste a rectangle through the form. Use `SurfaceSession` to send pointer and keyboard events. Use `RasterCanvas` for pixel comparisons. Set `Metrics::ink` to sample a fixed monochrome font. The default glyphs are deterministic placeholders. Form snapshots show layout, simple paint, text and focus. Native text shaping, platform dialogs, IME composition and compositor effects still require native tests.

```sh
cmake --build build --config Release --target xn_public_api_test xn_file_drop_test
ctest --test-dir build -C Release -R "^(public_api|file_drop)$" --output-on-failure --no-tests=error
```

[Public API tests](../tests/public_api.cpp) and [drop tests](../tests/file_drop.cpp) run without opening a desktop. The full suite also checks keyboard focus in `native_viewport`, editing in `gallery_table_windows` or `gallery_table_edit`, and static linking in `extension_footprint`.

## Upgrade from 0.49

Rebuild all applications and plugins together. Existing short aggregate initializers and legacy canvas implementations still compile. The new virtual method and members change the C++ ABI. Do not mix 0.49 object files with 0.50 headers or archives.
