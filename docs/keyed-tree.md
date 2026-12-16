# A multi-select object tree

For an editable tree in a form with integer node IDs, see [TreeView](tree-view.md). Use `KeyedTree` for a standalone surface with string keys.

Link `xn_keyed_tree` and `xn_workspace`. Include `<xn/keyed_tree.hpp>` and `<xn/dock.hpp>`. Keep the tree at the same address for the duration of the workspace. Its keys are application strings, so a GUID can be used without narrowing it to a widget ID.

```cpp
xn::ui::KeyedTree tree;
tree.setItems({{"world", "", L"World"}, {"brush-a", "world", L"Brush"},
               {"brush-b", "world", L"Brush"}, {"room", "", L"Room"}});
tree.onSelection = [&](const auto& ids) { inspector.show(ids); };
tree.allowDrop = [&](const auto& ids, const auto& parent) {
    return document.canReparent(ids, parent);
};
tree.onDrop = [&](const auto& ids, const auto& parent) {
    if (document.reparent(ids, parent)) tree.setItems(document.treeItems());
};
workspace.addPanel({42, L"Objects", tree.surface()});
```

Supply parent-first rows. Duplicate keys, missing parents and cycles are rejected before replacing the current snapshot. Surviving keys retain selection and expanded state. `select(keys)` changes selection silently. `selected()` returns keys in document order. For a label-only change call `tree.setLabel(key, text)` and `workspace.repaint()`. This retains the current drag, scroll position and selection. Unknown keys return false.

Click to select one row, Ctrl-click (also Command-click on macOS) to toggle and Shift-click to select a visible range. Dragging a selected member carries the whole selection. Release over a target to request an application decision. Self and descendant drops are ignored. Escape or loss of pointer capture cancels the gesture. The model changes when the application supplies an updated snapshot. [Gesture tests](../tests/keyed_tree.cpp) · [Native window test](../tests/native_viewport.cpp)
