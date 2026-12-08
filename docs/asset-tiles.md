# Asset tiles in a dockable form

Link `xn_workspace` for a dock panel or `xn_ui` for a standalone form. The Windows, Linux/X11 and macOS backends use the same `<xn/ui.hpp>` API. A tile has a positive asset ID, a name and a secondary caption. The widget ID is local to the form. Keep asset IDs stable across refreshes and sort changes.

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

Here `previews`, `inspector`, and `openAsset` are application-owned. The [complete demo](../examples/content_browser.cpp) generates sample material thumbnails on demand and uses placeholders for meshes. The callback runs synchronously during painting. Return cached data and queue expensive reads or decoding separately. When an image is ready, call `view.tiles(browser)->refresh()` on the UI thread. Only visible tiles request thumbnails. Keep providers read-only during painting.

- Use `setItems(std::move(next))` on the mounted tile view to replace the snapshot and its thumbnail provider. It preserves surviving selection by ID. Removing the selected asset clears selection to zero. Duplicate or nonpositive IDs reject the update and preserve the prior snapshot.
- Call `select(id)` for a silent programmatic selection, or `select(0)` to clear it. Programmatic updates do not send user events. Refresh dependent views after replacing a snapshot.
- Use `setTileWidth(logicalPixels)` to change density. Width is clamped to 64–320 logical pixels. The viewport wraps at its actual width and scrolls vertically. Click to select, use the arrows, Home, End or Page Up/Down to navigate, and press Enter or double-click to activate.
- Borrow the controller from the mounted form. Multiple widgets and multiple mounted copies have independent selections and scroll positions. On Linux and macOS put a growing grid last in a column to fill the remaining height; use `minViewportHeight` for a fixed-height row.

## Try it

Run `XnContentBrowser` and select **Steel**. Narrow the host until the tile moves to another row. Press **Обновить список** or **Ctrl+R** (**⌘R** on macOS) to reverse the snapshot. The selection indicator and the status line still identify Steel, ID 309. Press Enter to show the activated asset in the window title. **Размер плиток** switches between two tile widths.

Run `ctest --test-dir build -C Release -R "tile_grid|content_browser" --output-on-failure --no-tests=error` to check layout, selection, thumbnail requests and native input. Use `xvfb-run -a` with xdotool on headless Linux.
