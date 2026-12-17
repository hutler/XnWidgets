# Edit a tree in a form

Link `xn_ui` for a standalone form or `xn_workspace` for a dockable form. Include `<xn/ui.hpp>`. Use the four-argument `treeView` for integer IDs, form focus and inline text entry. For a separate surface with application string keys such as GUIDs, see [KeyedTree](keyed-tree.md). Existing three-argument form trees retain single selection.

## Try the hierarchy

Open **XnWidgets → Иерархия**. Click **Платформа** and Ctrl-click **Точка старта** (Command-click on macOS). Drag either selected row onto **Окружение**. The branch opens and both objects stay selected. Drag them back to **Сцена**, or press Esc during the drag to leave them in place. Shift-click selects a range of visible rows.

Click one object. Press F2 or choose **Переименовать**. Submit a blank name to see the validation error. Type a name and press Enter, then check **Инспектор**. Esc discards a draft. The [demo](../examples/workspace.cpp) keeps the document in memory until exit.

## Bind a document

Give every node a unique, positive `TreeNode::id`. The `parent` field is the **index** of an earlier node in this snapshot, with `-1` for a root. The initial selection is also an index. Recompute parent indices after a move and keep the object IDs. For example, `{{-1,L"World",{},{},10},{0,L"Light",{},{},20}}` gives Light the parent ID 10.

The following sketch uses application methods on `document` that validate a move, produce a candidate document and serialize it into parent-first rows. Keep captured objects alive while the form is mounted.

```cpp
namespace ui = xn::ui;
constexpr ui::Id hierarchy = 31;
ui::TreeOptions options;
options.multiple = true;
options.canRename = [](ui::Id id) { return id != 10; };
options.rename = [&](ui::Id id, const std::wstring& text) -> std::wstring {
    if (text.find_first_not_of(L" \t\r\n") == std::wstring::npos)
        return L"Enter a name";
    document.rename(id, text);
    return {};
};
options.allowDrop = [&](const auto& ids, ui::Id parent) {
    return document.canMove(ids, parent);
};
options.onDrop = [&](ui::TreeView& tree, const auto& ids, ui::Id parent) {
    auto next = document.withMovedSubtrees(ids, parent);
    if (tree.setNodes(next.rows())) document.swap(next);
};
ui::Form form;
form.content = ui::treeView(hierarchy, document.rows(), 0, std::move(options));
form.onChange = [&](ui::FormView& view, ui::Id id) {
    if (id == hierarchy)
        inspector.show(view.tree(id)->selectedIds(), view.selectedTreeId(id));
};
```

- `view.tree(id)` returns a borrowed pointer while the options-enabled tree is mounted. Check for null when the control is optional. `selectedIds()` returns keys in snapshot order. `selectedTreeId(id)` is the current key or 0. `selectIds({20,30})` selects silently with 30 as the current key and range anchor. Empty input clears the selection. Missing or duplicate keys reject the entire request.
- Use `beginRename(key)` for a toolbar action. A missing `rename` handler disables inline editing. Return an error to keep the draft editable. On success, update the document and return an empty string. The tree applies the submitted label automatically. For changes originating elsewhere, use `FormView::setTreeText`.
- Supply both drop callbacks. The tree rejects self and descendant targets before calling the pure validator. Returning false preserves order, selection and expanded branches. A structural refresh invalidates an active drag. The application receives the complete selection once on acceptance. If both an ancestor and a child are selected, reparent only selected roots to keep the subtree intact.
- `TreeView::setNodes` and `FormView::setTreeNodes` replace the snapshot silently. Surviving IDs stay selected. Refresh dependent controls yourself after programmatic changes.

## Test a mounted tree

Link `xn_testing` and include `<xn/extensions/testing.hpp>`. Construct a `testing::Session` with the application's form or use the session returned by `workspace.form(panelId)`. Actions take a control ID followed by stable node IDs. The [runnable test](../tests/tree_session.cpp) checks the real options, model and callbacks.

```cpp
// s is a reference to the mounted testing::Session, tree is the control ID.
if (!s.selectTree(tree, {12, 80}) || !s.beginTreeRename(tree, 80)) return 1;
if (!s.submitTreeRename(tree, L"Oak")) return 2;  // Inspect s.draft(tree)->error on rejection.
if (!s.beginTreeDrag(tree, 12) || !s.dropTree(tree, 90)) return 3;
```

- `selectTree` requires `TreeOptions`. It validates the entire selection, focuses the control and sends one `onChange` when the selected set or current node changes. The last ID sets the anchor. Use `TreeView::selectIds` for silent setup.
- Three-argument trees also support [arrow navigation](workspace-testing.md#navigate-documents-with-arrow-keys). Use `s.send({dock::KeyboardKind::press, dock::Key::down, 0, false, true})` for Shift+Down on a multiple-selection tree. Left and Right navigate branches. Enter invokes the selected row's action.
- F2 requests a rename of the current node. `beginTreeRename` checks the same permissions by ID. Rejection retains the draft and error. Retry with `submitTreeRename` or call `cancelTreeRename`.
- Start a drag from a selected node. Both drop callbacks must be present. `dropTree` returns true only after delivering one `onDrop` with keys in snapshot order. A veto, missing key, descendant, cancellation or replaced snapshot prevents delivery. Use `cancelTreeDrag` to cancel explicitly.
- Escape cancels an active drag or rename. Use `WorkspaceSession::send` to include global shortcuts in the test. `Session::send` addresses the local form directly.

## Large trees

Run `ctest --test-dir build -C Release -R "^tree_interaction$" -V`. The [headless test](../tests/tree_interaction.cpp) exercises rejection, cancellation, range anchors, editing and refresh. On one Windows x64 Release build, five runs with 100,000 nodes (100 roots, 999 children each) had median times of 7.84 ms to build the model, 0.10 ms to reveal and inspect one branch and 12.80 ms for full replacement. A 350 × 440 viewport requested 20 labels. These timings exclude native controls and window creation and are illustrative only.

Win32 materializes child items as branches open. The shared desktop model traverses expanded branches and draws only viewport rows. Both validate and index the full snapshot. Prefer point updates for label changes. For slow storage or repeated large structural updates, loading children on demand would require explicit loading placeholders and cancellation of stale results. This API takes complete snapshots and includes no background loader.
