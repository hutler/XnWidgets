# Asset tiles in a dockable form

Link `xn_workspace` for a dock panel or `xn_ui` for a standalone form. The Windows, Linux/X11 and macOS backends use the same `<xn/ui.hpp>` API. A tile has a positive asset ID, a name and a secondary caption. The widget ID is local to the form. Keep asset IDs stable across refreshes and sort changes.

Construct the widget with `tileView(...)`, including for an initially empty browser. This call brings in the tile model from the static library. Assigning `Type::tiles` to a plain widget bypasses that step. Each mounted copy gets its own selection, scroll position and rename session.

```cpp
xn::ui::TileItems assets;
assets.items = {{101, L"Basalt", L"Material"}, {412, L"Crate", L"Mesh"}};
// Optional. Return a cached xn::ui::Icon, or nullptr to draw the built-in placeholder.
assets.thumbnail = [&](xn::ui::Id id, int requestedPixels) { return previews.lookup(id, requestedPixels); };

constexpr xn::ui::Id browser = 1;
xn::ui::Form form;
form.content = xn::ui::column({xn::ui::tileView(browser, std::move(assets), 128)});
form.onChange = [&](xn::ui::FormView& view, xn::ui::Id id) {
    if (id == browser) inspector.show(view.tiles(browser)->selectedId());
};
form.onAction = [&](xn::ui::FormView& view, xn::ui::Id id) {
    if (id == browser) openAsset(view.tiles(browser)->selectedId());
};
workspace.addPanel({10, L"Content Browser", std::move(form)});
```

Here `previews`, `inspector`, and `openAsset` are application-owned. The [complete demo](../examples/content_browser.cpp) generates sample material thumbnails on demand and uses placeholders for meshes. The callback runs synchronously during painting. Return cached data and queue expensive reads or decoding separately. When an image is ready, call `view.tiles(browser)->refresh()` on the UI thread. Only visible tiles request thumbnails. Avoid mutating the document or refreshing the view during paint. For delayed replies use the optional [xn_thumbnails cache](thumbnails.md). The demo's **10 000** button toggles the full synthetic library.

- Use `setItems(std::move(next))` on the mounted tile view to replace the snapshot and its thumbnail provider. Surviving IDs stay selected. If the primary asset disappears, the first selected survivor in display order becomes primary. An empty selection has ID zero. Duplicate or nonpositive IDs reject the update and preserve the prior snapshot.
- Call `select(id)` for a silent programmatic selection, or `select(0)` to clear it. Programmatic updates do not send user events. Refresh dependent views after replacing a snapshot.
- Use `setTileWidth(logicalPixels)` to change density. Width is clamped to 64–320 logical pixels. The viewport wraps at its actual width and scrolls vertically. Click to select, use the arrows, Home, End or Page Up/Down to navigate, and press Enter or double-click to activate.
- Borrow the controller from the mounted form. Multiple widgets and multiple mounted copies have independent selections and scroll positions. A growing grid shares extra space along its parent’s axis. Use `minViewportHeight` for its natural height and set `grow = false` for a fixed-height row in a column.

## Group selection and drag

Pass `TileOptions` when the tool needs multiple selection or pointer callbacks.

```cpp
xn::ui::TileOptions options;
options.multiple = true;
options.onDrag = [&](xn::ui::TileDragPhase phase, const xn::ui::TileEvent& event) {
    if (phase == xn::ui::TileDragPhase::drop && catalog.canMove(event.ids, event.target)) {
        catalog.moveBefore(event.ids, event.target);
        workspace.form(panelId)->tiles(browser)->setItems(catalog.snapshot());
    }
};
options.onContext = [&](const xn::ui::TileEvent& event) {
    assetMenu.open(event.ids, event.pointer.screenX, event.pointer.screenY);
};
auto widget = xn::ui::tileView(browser, std::move(assets), 128, std::move(options));
```

- Ctrl-click (⌘-click on macOS) toggles one asset. Shift-click or Shift-navigation selects from `anchorId()` through the target in display order. Ctrl/⌘+Shift-click adds the range to the selection. Removing the anchor resets it to the primary selection.
- Read `selectedIds()` in `onChange` for current display order. A right-click on a selected member supplies the group to `onContext`. A right-click on another asset first selects it.
- Drag from empty space or a gap to draw a selection box. Tiles that touch the box highlight as you move. Release to commit the selection in one change, or press Esc to keep the previous selection. Shift adds the tiles touched by the box and Ctrl (⌘ on macOS) toggles them. A plain click on the background clears selection. Refreshing the list during a box gesture discards the preview.
- Pressing a selected tile keeps its group together until release. Moving five logical pixels starts the drag. The begin and drop events carry the same source IDs in their original order, including across a refresh. The target is hit-tested on release. Zero means the pointer is over a gap or outside the source grid. Use the native screen coordinates when the application handles an external destination.
- The application decides which drops to accept and updates its model once. Esc cancels the gesture. Removing a dragged asset during a refresh also sends `cancel`. The library highlights the hovered destination while dragging.

## Edit a tile name in place

Call `beginRename` on a mounted tile view with a stable item ID, initial text and application callbacks. The field opens under the icon with the initial text selected. It follows the ID when the grid wraps, the scale changes or the snapshot is reordered. The selection of assets is preserved.

To start an edit by double-clicking the name, set `options.onRenameRequest` before constructing the tile view. The callback receives the clicked ID and can use the same rename command as your toolbar. For example, assign `options.onRenameRequest = editName;` where `editName(Id id)` starts the edit shown below. Double-clicking the preview or pressing Enter on the grid activates the asset. When the callback is omitted, double-clicking the name also activates it.

```cpp
auto* tiles = workspace.form(panelId)->tiles(browser);
bool opened = tiles->beginRename(id, initialName, {
    [&, tiles](xn::ui::Id key, const std::wstring& draft) {
        if (!catalog.tryRename(key, draft)) return false;
        tiles->setItems(catalog.snapshot());
        return true;
    },
    [&](xn::ui::Id key) { catalog.discardTemporaryItemIfPresent(key); }
});
```

In this example `catalog` is the application's model. The commit callback runs on Enter. Return false to keep the draft, caret and selection for correction. Return true after applying the change. The callback may publish a snapshot that replaces a temporary ID with its permanent ID. Esc, focus loss or removal of the edited ID cancels the draft. The cancel callback is optional. Keep callback captures alive for the edit session.

`beginRename` returns false for an unknown ID, an active edit, a missing commit callback, a multiline initial value or a field that cannot be mounted. The application owns the creation of temporary tiles, validation rules and file operations.

## Try it

Run `XnContentBrowser` and select **Steel**. Narrow the host until the tile moves to another row. Press **Обновить список** or **Ctrl+R** (**⌘R** on macOS) to reverse the snapshot. The selection indicator and the status line still identify Steel, ID 309. Press Enter to show the activated asset in the window title. **Размер плиток** switches between two tile widths.

Run `ctest --test-dir build -C Release -R "tile_grid|content_browser" --output-on-failure --no-tests=error` to check layout, selection, thumbnail requests and native input. Use `xvfb-run -a` with xdotool on headless Linux.

From the initial order, click **Oak**, Shift-click **Crate**, then Ctrl-click **Steel** (⌘-click on macOS). Press **Обновить список**. The status shows **Crate, Oak** in the reversed order. Drag either selected tile onto **Arch** and release. The catalog now starts with **Crate, Oak, Arch**.

Double-click the name **Crate** under its thumbnail. You can also select the tile and click **Имя** or press **Ctrl+E** (**⌘E** on macOS). Type **Oak** and press Enter. The demo flags the duplicate. Narrow the window, append **2**, then press Enter again to keep **Oak2**.
