# Build a dockable object inspector

Build a two-window tool with an object tree and a property grid. Editing a name updates the tree as you type. Close the main Objects window with an object selected. The next launch restores the selection, its properties and the arrangement of the panels.

## 1. Build the example

Use Windows 10/11, CMake 3.20+ and Visual Studio 2022 with **Desktop development with C++**. Run these commands in PowerShell. If you already have this release checked out, start at the first CMake command in the repository root.

```powershell
git clone --branch v0.56.0 --depth 1 https://github.com/hutler/XnWidgets.git
cd XnWidgets
cmake -S examples/object-inspector -B build/inspector -G "Visual Studio 17 2022" -A x64
cmake --build build/inspector --config Release --target XnObjectInspector
.\build\inspector\Release\XnObjectInspector.exe
```

On Linux/X11 or macOS, configure a standalone build from the same checkout.

```sh
cmake -S examples/object-inspector -B build/inspector -DCMAKE_BUILD_TYPE=Release
cmake --build build/inspector --target XnObjectInspector
./build/inspector/XnObjectInspector
```

Copy the contents of the [example directory](../examples/object-inspector) to start your own project. It contains the [application](../examples/object-inspector/main.cpp), [name search](../examples/object-inspector/tree_search.hpp), [property store](../examples/object-inspector/object_store.hpp) and [CMake project](../examples/object-inspector/CMakeLists.txt). Configure the copy with `cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DXNWIDGETS_SOURCE_DIR="C:/src/XnWidgets"`, substituting your checkout path. Link `xn_workspace`, `xn_properties`, `xn_history`, `xn_multi_edit`, `xn_search_field` and `xn_automation` for this example. Run the [local automation check](automation.md) with `--automation-check` to exercise the mounted panels without saving any changes.

## 2. Give objects stable IDs

In `main.cpp`, the application owns an `Objects` map and a `selected` object ID for the lifetime of `workspace.run()`. The map holds the name, layer and visibility of each editable object. The Scene folder has a tree ID and no property record.

| Tree row on first launch | Parent row | Stable ID | Initial inspector values |
| --- | --- | --- | --- |
| 0 · Scene | −1 (root) | 10 | All fields disabled |
| 1 · Camera | 0 | 40 | Camera, checked, Default |
| 2 · Key light | 0 | 70 | Key light, unchecked, Lighting |

The **Set dressing** branch contains **Foreground** and **Background**, each with 48 editable props. Object IDs are unique across both groups even when the displayed names match.

`treeNodes()` builds a parent-first snapshot. Each `TreeNode::parent` points to an earlier **row index**. Each `TreeNode::id` holds a unique positive **object or folder ID**. Find the saved ID in the current snapshot and pass its row index to `treeView`. A cleared selection uses index −1. During editing, read the stable ID via `selectedTreeId(tree)`.

## 3. Send tree selection to the inspector

Create a `ui::Form` for the hierarchy. Its `onChange` callback receives the tree's `FormView&`. Record the selection first, then look up the other panel's live form on the UI thread.

```cpp
selected = view.selectedTreeId(tree);
auto* inspector = workspace.form(inspectorPanel);
if (!inspector) return;
```

Call `properties.load(*inspector, objects.count(selected) != 0)` when the workspace opens and after selection changes. The loader populates fields silently and clears and disables them for a folder. Selecting a different object leaves document history untouched.

The [search field](search-field.md) routes **Clear** and **Esc** through a single change handler. Save the tree viewport before the first nonempty query and restore it when the query becomes empty. Keep the matching rules in the application.

## 4. Send property edits back to the model

Build a `ui::PropertySet` from `textProperty`, `flagProperty`, `choiceProperty` or `numberProperty`. Each field has a stable widget ID, caption, typed reader and writer, and an optional validator. Use [`properties.categories(...)`](multi-edit.md#define-categories-and-a-choice) for collapsible sections or `properties.grid()` for a flat grid. In `onChange`, call `properties.edit(view, id)`. A returned message describes a validation or write error and can be displayed beside the grid. An empty message means success. Unknown IDs return `std::nullopt`.

A numeric scale binding in an application with a `double scale` can be declared as follows.

```cpp
xn::ui::PropertySet properties({
    xn::ui::numberProperty(12, L"Scale",
        {[&]{ return scale; }, [&](double next){ scale = next; return true; }},
        {0.5, 4.0, 0.25})
});
```

The example binds the name, layer and visibility to the selected object's ID. Its name writer updates the tree with `setTreeText(tree, id, label)` before committing the name. An empty name displays as **(unnamed)** and remains editable. When a search is active, the example rebuilds the filtered rows because a renamed object can enter or leave the results. Rejected input stays visible until corrected or another object is selected.

Both panels expose Undo and Redo for one document-owned `xn::History`. Each successful write records callbacks capturing the edited object's ID and its old and new values. Consecutive name changes are grouped until selection changes or a different command is recorded. History lasts for the current process.

For more than one object, **Group...** opens a checklist keyed by object ID. Use [group editing](multi-edit.md) to load mixed values silently and commit all changes as one history entry. Choose **Display → Layer → Overlay** and press **Ctrl+Z** to restore each previous layer. **Single** returns to the current tree row.

## 5. Restore and save across launches

Load `objects.ini` before constructing either form. Each entry holds an object ID, name, layer and visibility. Older profiles retain their names and flags and use the initial layer for each object. Windows stores UTF-16 records under `%LOCALAPPDATA%\XnWidgets\ObjectInspector`. Linux writes UTF-8 records under `$XDG_CONFIG_HOME/XnWidgets/ObjectInspector`, defaulting to `~/.config/XnWidgets/ObjectInspector`. macOS uses `~/Library/Application Support/XnWidgets/ObjectInspector`.

Read the selected ID and optional tree viewport from `view.ini`. Profiles from 0.12.3 retain their selection and start with the default branch expansion. A missing or obsolete selected ID falls back to the camera. The Scene folder and a cleared selection (ID 0) are valid states.

Before entering the message loop, call `workspace.setLayoutFile(directory / L"layout.xndock")` and check its result. Then register the panels and run the workspace:

```cpp
if (!workspace.addPanel({hierarchyPanel, L"Objects", std::move(hierarchy)}) ||
    !workspace.addPanel({inspectorPanel, L"Inspector", std::move(inspector)})) return 1;
const auto savedViewport = inspector::loadViewport(viewFile);
std::optional<ui::TreeViewport> finalViewport;
dock::WorkspaceEvents events;
events.onOpened = [&] {
    if (auto* view = workspace.form(hierarchyPanel)) {
        if (savedViewport) view->setTreeViewport(tree, *savedViewport);
        syncInspector(*view);
    }
    updateButtons();
};
events.onClosing = [&] {
    if (beforeSearch) {
        selected = beforeSearch->selected;
        finalViewport = beforeSearch->viewport;
    } else if (auto* view = workspace.form(hierarchyPanel)) {
        selected = view->selectedTreeId(tree);
        finalViewport = view->treeViewport(tree);
    }
};
const int result = workspace.run({{hierarchyPanel}, {inspectorPanel}}, events);
```

The initial groups open two windows on first launch. A saved layout takes precedence on subsequent launches. The workspace writes panel groups, split sizes and floating-window bounds when the user closes the main host. Closing just the floating inspector returns its panel to the other host.

Restore the viewport after the workspace applies the native window layout. Capture it before the controls are destroyed. Store the expanded IDs, the first visible ID and the horizontal offset together with the selection. Scrolling or expanding a branch alone is enough to update `view.ini`. Read the [keyed tree contract](collections.md) for missing nodes and scroll bounds.

Keep the object model alive until `run()` returns. Successful edits mark it as changed. On exit, write a changed model to a temporary file, replace `objects.ini` only after all records have been written, and report any failure. The [workspace API](../include/xn/dock.hpp) and [docking guide](docking.md) cover the layout lifecycle and monitor changes.

## 6. Search and return to the hierarchy

On the first nonempty query, capture the full tree's selected ID and viewport once. Match the query against the complete model using a case-insensitive Unicode substring. Keep matching rows and their ancestors, remap parent indices and expand the matching paths. Two objects with the same name retain distinct IDs. An empty result disables the inspector. A result being renamed stays available while you type. Changing the query runs the search again.

When the query becomes empty, rebuild from the current model so edits survive, restore the original selection, then restore the viewport. The same saved location is used if the workspace closes during a search. The next launch opens the full hierarchy.

## 7. Verify the result

1. Select **Key light**, type **Rim light** into Name and check **Show object**. The selected tree row immediately reads **Rim light**.
2. Select **Scene**. The inspector clears and disables all three fields. Select **Rim light** again. The new name and checked state return.
3. Drag the **Inspector** tab over **Objects**. Release on the right arrow of the docking guide. Select **Camera** in the tree and rename it **Orbit camera**. Switch between the two objects to check that each retains its own values.
4. Double-click the docked **Inspector** tab to float it again. Select **Rim light** and confirm the floating inspector follows the selection.
5. Move and resize the floating **Inspector**. Leave **Rim light** selected, close **Objects**, then relaunch. Before clicking anything, check that **Rim light** is selected and its name and checked visibility are already displayed in the restored inspector.
6. Select **Orbit camera**, close **Objects** without editing any fields, and relaunch. The inspector now opens on **Orbit camera**.
7. Leave the camera selected. Expand **Set dressing → Foreground** using the arrows and scroll until **Prop 20** is the first visible row. Close **Objects** and relaunch. **Prop 20** is still at the top, **Foreground** is expanded and the inspector still shows the camera. Try scrolling in **Background** and restarting again without selecting or editing a prop.
8. Type **prop 27** in **Search by name**. Inspect the two matches under **Foreground** and **Background**. Click **Clear** or erase the query. The original branches, top row, horizontal position and selected object return.

The native interaction test uses an isolated profile. It checks the floating window bounds, selection and field values across process restarts, including a selection-only session, a cleared selection and older profiles. Run it from the repository root:

```powershell
cmake -S . -B build/check -G "Visual Studio 17 2022" -A x64 -DXN_BUILD_EXAMPLES=ON -DBUILD_TESTING=ON
cmake --build build/check --config Release --target XnObjectInspector xn_property_grid_test
ctest --test-dir build/check -C Release -R "^object_inspector_walkthrough_windows$" --output-on-failure --no-tests=error
```
