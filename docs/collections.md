# Desktop collection widgets

Link `xn_ui` and include `xn/ui.hpp` to display these widgets on Windows, Linux/X11 and macOS. The [gallery](../examples/gallery.cpp) hosts a property grid, a tree with folder icons and a virtual table of 100,000 editable documents.

Construct controls with `listBox`, `treeView` or `tableView`, even when starting with empty data. These factories bring in the row collection backend. Assigning a type to a plain `Widget` bypasses that setup. Asset tiles have their own [factory and backend](asset-tiles.md).

`propertyGrid` accepts label/editor pairs. Editors retain their usual IDs and `FormView` events. Give grids the same label width to align columns across collapsible `section` groups.

A `treeView` can accept updates while its form is open. Give each `TreeNode` a unique positive `id` that identifies the same object across updates. In each snapshot, `parent` is the index of an earlier row, or −1 for a root. Trees created with the original index-only API continue to work.

```cpp
std::vector<xn::ui::TreeNode> rows{{-1, L"Scene", {}, {}, 10}, {0, L"Light", {}, {}, 42}};
auto tree = xn::ui::treeView(1, rows, 1);  // Initial selection is a row index.
// In a FormView callback, with the application's rows still available:
rows[1].text = L"Key light";
view.setTreeNodes(1, rows);
auto objectId = view.selectedTreeId(1);    // 42
```

`setTreeNodes` preserves the selected ID, expanded branches and the top visible row when possible. Deleting the selection chooses its nearest surviving ancestor, or clears it. Deleting the top row anchors the view at its next surviving visible neighbour, then its predecessor. Use `setSelectedTreeId` to select explicitly. Programmatic updates are silent. Invalid IDs and parent indices return `false` and preserve the current tree.

For virtual tables with editable rows, see the [keyed table walkthrough](build-a-tool.md).

## Activate a record

Use `onChange` to update an inspector when selection changes. Use `onAction` to open a record. Enter activates the selected item while the list, table or tree has focus, even in a form with a default button. Double-clicking a row or tree leaf activates it. Double-clicking a branch toggles expansion. If the record under the pointer changes between clicks, activation is cancelled.

```cpp
form.onAction = [&](xn::ui::FormView& view, xn::ui::Id widget) {
    if (widget == documentsTable) {
        if (auto key = view.selectedTableRowId(widget)) openDocument(key);
    }
};
```

## Refresh a record

Use `view.setTreeText(tree, objectId, label)` to rename one keyed node. It preserves selection and updates children in collapsed branches. Use `setTreeNodes` when filtering, inserting or reordering rows.

After changing a record read by an existing virtual table's cell callback, call `view.refreshTableRow(table, recordId)` on the UI thread. The table requests that row's current values on repaint. Keep the provider's data alive for the lifetime of the table. Both keyed operations return false for an unknown ID.

Tree and toolbar icons accept optional raster variants. Keep the ordinary raster in `Icon::pixels` and add larger sizes to `Icon::variants`. Each raster has its own width, height and straight-alpha pixels. At the window's current DPI and form scale, the renderer uses the smallest raster that covers the requested size, falling back to the largest valid raster.

## Icon toolbars

Pass commands to `ui::toolbar` inside a form column. The default draws icons alongside their captions. In compact mode each valid icon gets a square button, and a command with a missing or invalid icon displays its caption. Keep the caption meaningful for accessibility and supply a tooltip for extra detail. A click, keyboard activation or shortcut calls the form’s existing `onAction` with the command ID.

```cpp
using namespace xn::ui;
Command add{1, L"Add", {L'D'}, L"Add one", addIcon};
form.content = column({toolbar({add, {2, L"Close"}}, ToolbarDisplay::iconsOnly)});
```

Here `addIcon` is a `std::shared_ptr<const Icon>`. Standalone forms support this toolbar on Windows, Linux/X11 and macOS. Command shortcuts use Ctrl on Windows and Linux and Command on macOS. [Runnable example](../examples/toolbar.cpp)

## Restore a keyed tree across sessions

`FormView::treeViewport(tree)` returns a `TreeViewport` with expanded branch IDs, the first visible row ID and a horizontal offset in 96-DPI logical pixels. It includes expanded descendants of collapsed branches. An unsupported or unkeyed control returns an empty optional.

Initialize the selection, then apply `setTreeViewport(tree, saved)` after layout. The current selection and its ancestor path survive. Obsolete branch IDs are ignored. If the saved top row is inside a collapsed branch, the tree scrolls to the visible ancestor. If that ID is gone, the native control keeps its available scroll position. Both axes are limited by the current window size and content.

In a docking workspace, use `WorkspaceEvents::onOpened` to restore the viewport and `onClosing` to capture it while the form is mounted. See the [complete inspector example](../examples/object-inspector/main.cpp).
