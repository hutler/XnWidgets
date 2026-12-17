# Test a workspace without opening windows

Use `xn::testing::WorkspaceSession` in a C++17 test that links only `xn_testing`. It uses the same docking tree, split geometry, shortcut lookup and XnDock layout reader and writer as [dock::Workspace](docking.md). Calls complete synchronously. No window server, monitor, event loop or graphics device is needed.

## Run the contract tests

From the repository root, configure a separate build directory. The optional `XN_HEADLESS_ONLY` switch skips desktop backends and examples, including X11 discovery on Linux. The same tests also run in a normal build.

```sh
cmake -S . -B portable -DXN_HEADLESS_ONLY=ON -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build portable --config Release --target xn_workspace_headless_test xn_tree_session_test xn_table_session_test
ctest --test-dir portable -C Release -R "^(workspace_headless|tree_session|table_session)$" --output-on-failure --no-tests=error
```

The [complete test](../tests/workspace_headless.cpp) saves a floating inspector to a temporary file, redocks it and restores the saved layout in another session with registration order reversed. It also checks a 3:1 split, mixed DPI metadata, hidden tabs, the last panel leaving the main window, pointer capture, focus cancellation, shortcut interception and invalid files.

The [mounted table test](../tests/table_session.cpp) also links `xn_table_tools`. It [copies and pastes TSV through a workspace panel](table-tools.md#test-a-mounted-table-without-a-clipboard) and verifies that a bad cell leaves the entire selection unchanged.

## Float an inspector and restore its location

```cpp
#include <xn/extensions/testing.hpp>

int main() {
    using namespace xn;
    auto open = [](testing::WorkspaceSession& app) {
        ui::Form scene, inspector;
        scene.content = ui::label(L"Canvas");
        inspector.content = ui::textField(1, L"Object");
        return app.addPanel({10, L"Scene", std::move(scene)}) &&
               app.addPanel({20, L"Inspector", std::move(inspector)}) &&
               app.open();
    };

    testing::WorkspaceSession app({800, 500, 144});
    if (!open(app) || !app.focusPanel(20)) return 1;
    auto* editor = app.form(20);
    if (!editor || !editor->edit(1, L"Crate") || !app.floatPanel(20)) return 2;
    auto saved = app.saveLayout();
    if (saved.empty() || app.windowCount() != 2 || !app.isPanelFloating(20)) return 3;
    if (!app.dockPanel(20, 10, dock::Placement::right)) return 4;
    if (app.windowCount() != 1 || app.focusedPanel() != 20 ||
        editor->focus() != 1 || editor->view().text(1) != L"Crate") return 5;

    testing::WorkspaceSession restarted;
    if (!open(restarted) || !restarted.restoreLayout(saved)) return 6;
    return restarted.isPanelFloating(20) && restarted.windowCount() == 2 ? 0 : 7;
}
```

Use `saveLayoutFile(path)` and `restoreLayoutFile(path)` for the same flow on disk. Saving uses atomic replacement. A failed restore returns `false` and leaves the current session intact. The layout records window frames, splits, tab order, visibility and active tabs. Save document data independently. Mounted form state persists during a move or restore in the same session.

## Navigate documents with arrow keys

Use the real form handler to open a document. Give the tree rows the same stable IDs as the panels. The tree and the document group must both be visible. In this example the first row is selected initially.

```cpp
using namespace xn;
testing::WorkspaceSession app;
ui::Form list, a, b;
list.content = ui::treeView(7, {{-1, L"B", {}, {}, 20}, {-1, L"A", {}, {}, 10}}, 0);
list.onChange = [&](ui::FormView& view, int field) {
    if (field == 7) app.activatePanel(view.selectedTreeId(7));
};
a.content = ui::textField(1, L"A");
b.content = ui::textField(1, L"B");
if (!app.addPanel({1, L"Documents", std::move(list)}) ||
    !app.addPanel({20, L"B", std::move(b)}) ||
    !app.addPanel({10, L"A", std::move(a)}) ||
    !app.open({{20, 10, 1}}) || !app.dockPanel(1, 20, dock::Placement::left) ||
    !app.focusPanel(1)) return 1;

if (!app.send({dock::KeyboardKind::press, dock::Key::down}) ||
    app.tabGroup(20).active != 10 || app.focusedPanel() != 1 ||
    app.form(1)->focus() != 7) return 2;
if (!app.send({dock::KeyboardKind::press, dock::Key::up}) ||
    app.tabGroup(20).active != 20) return 3;
```

The [workspace test](../tests/workspace_headless.cpp) checks the active ID, both focus IDs, the draft and the number of notifications after each transition. It repeats the sequence with the documents in a floating window. For group selection, renaming and moving nodes, see [mounted tree actions](tree-view.md#test-a-mounted-tree).

## Route input

- Register forms and painted surfaces with distinct positive IDs and nonempty titles. A surface needs a paint callback. Call `open({{10, 20}, {30}})` for two initial windows or `open()` for a single tab group. Every registered ID must occur exactly once.
- Use `activatePanel(id)` to select an open tab while preserving keyboard focus in another group. Focus clears if its own tab becomes inactive. Hidden and unknown IDs return false. The [tree navigation test](../tests/workspace_headless.cpp) covers docked and floating documents.
- Use `activatePanel(id, xn::dock::FocusPolicy::restore)` or `focusPanel(id)` to select a visible tab and move focus there. `focusPanel(0)` clears focus. `form(id)` returns the mounted [testing::Session](input-and-testing.md#test-without-a-window-server). Its direct methods operate locally. Focus the panel before sending workspace keys.
- For a pointer event, add the panel's `bounds(id)` origin to local coordinates and call `send(windowOf(id), event)`. Coordinates are logical. The test host reserves 28 units for tabs. Only active bodies have bounds. A primary press activates a form item. A surface receives local coordinates and the size of its body. A handled press captures motion in its window until release, cancellation or focus loss.
- Register `setCommands(commands, onShortcut)` before opening. Send a key with `app.send({dock::KeyboardKind::press, dock::Key::s, 31, true})`. The optional interceptor runs before the matching command. Unhandled input reaches the focused surface or form. Tab and Shift+Tab traverse a form. Arrow keys navigate its focused tree. Use `Session::edit` for text.
- Window 1 stays present even when empty. Use `dockPanel(id, 0, dock::Placement::tabs)` to return a lone panel there. An emptied floating window is removed. Query `windowOf(id)` again after restoring or resetting a layout. Only panel IDs are persistent.
- Use `setPanelVisible` for hiding, `tabGroup` to inspect visible tab order and selection, and `resetLayout` for the original groups. Hidden tabs keep their slots and form instances.

Test physical drag gestures, window positions on real monitors, system window chrome, native text input and GPU lifecycle separately with the desktop backend. This test host rejects `NativePanel` and does not run frame callbacks.
