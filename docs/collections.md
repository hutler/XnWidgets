# Windows collection widgets

Link `xn_ui` and include `xn/ui.hpp` to display these widgets on Windows. The [gallery](../examples/gallery.cpp) hosts a property grid, a tree with folder icons and a virtual table of 100,000 editable documents.

`propertyGrid` accepts label/editor pairs. Editors retain their usual IDs and `FormView` events. Give grids the same label width to align columns across collapsible `section` groups.

On Windows, a `treeView` can accept updates while its form is open. Give each `TreeNode` a unique positive `id` that identifies the same object across updates. In each snapshot, `parent` is the index of an earlier row, or −1 for a root. Trees created with the original index-only API continue to work.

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
