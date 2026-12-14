# Editing, input and rendering in 0.50

Start **XnShowcase** and search for **Input Lab**. Click the canvas, hold A, then click the other panel in the standalone demo. The canvas reports repeats and forgets held keys when focus moves. Drag local files over either panel. The sample displays paths without opening them. See [the surface](../examples/input_lab.hpp) and [the receiving form](../examples/input_lab.cpp).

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

## Accept external files

Assign the same signature to `Form::onFiles` or `Surface::onFiles`. A handler receives `enter`, optional `move` events, then `leave` or `drop`. Coordinates are local to the receiving form or canvas. A false return on enter rejects the drag until it exits the receiver. A false return on move rejects the current position. Only drop carries paths. Return true from drop after accepting the copy.

```cpp
form.onFiles = [&](const xn::FileEvent& event) {
    if (!allowImport) return false;
    if (event.phase == xn::FilePhase::drop) queueImport(event.paths);
    return true;
};
```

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

`beginCell`, `draft`, `submitCell` and `cancelCell` exercise keyed edits in memory. Use `SurfaceSession` to send pointer and keyboard events. Use `RasterCanvas` for pixel comparisons. Set `Metrics::ink` to sample a fixed monochrome font. The default glyphs are deterministic placeholders. Form snapshots show layout, simple paint, text and focus. Native text shaping, platform dialogs, IME composition and compositor effects still require native tests.

```sh
cmake --build build --config Release --target xn_public_api_test xn_file_drop_test
ctest --test-dir build -C Release -R "^(public_api|file_drop)$" --output-on-failure --no-tests=error
```

[Public API tests](../tests/public_api.cpp) and [drop tests](../tests/file_drop.cpp) run without opening a desktop. The full suite also checks keyboard focus in `native_viewport`, editing in `gallery_table_windows` or `gallery_table_edit`, and static linking in `extension_footprint`.

## Upgrade from 0.49

Rebuild all applications and plugins together. Existing short aggregate initializers and legacy canvas implementations still compile. The new virtual method and members change the C++ ABI. Do not mix 0.49 object files with 0.50 headers or archives.
