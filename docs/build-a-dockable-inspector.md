# Build a dockable object inspector on Windows

Build a two-window tool with an object tree and a property grid. Selecting an object loads its fields. Editing its name updates the tree as you type. You can move the Inspector tab between windows while editing. All edits live for the current session.

## 1. Build the two-file example

Use Windows 10/11, CMake 3.20+ and Visual Studio 2022 with **Desktop development with C++**. Run these commands in PowerShell. If you already have this release checked out, start at the first CMake command in the repository root.

```powershell
git clone --branch v0.12.1 --depth 1 https://github.com/hutler/XnWidgets.git
cd XnWidgets
cmake -S examples/object-inspector -B build/inspector -G "Visual Studio 17 2022" -A x64
cmake --build build/inspector --config Release --target XnObjectInspector
.\build\inspector\Release\XnObjectInspector.exe
```

The application consists of [main.cpp](../examples/object-inspector/main.cpp) and [CMakeLists.txt](../examples/object-inspector/CMakeLists.txt). To start your own project, copy both files to an empty folder and configure there with `cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DXNWIDGETS_SOURCE_DIR="C:/src/XnWidgets"`, substituting your checkout path. Link `xn_workspace`; it brings in the form widgets.

## 2. Give objects stable IDs

In `main.cpp`, the application owns an `Objects` map and a `selected` object ID for the lifetime of `workspace.run()`. The map holds the name and visibility of each editable object. The Scene folder has a tree ID and no property record.

| Tree row at startup | Parent row | Stable ID | Inspector |
| --- | --- | --- | --- |
| 0 · Scene | −1 (root) | 10 | Both fields disabled |
| 1 · Camera | 0 | 40 | Camera, checked |
| 2 · Key light | 0 | 70 | Key light, unchecked |

`treeNodes()` builds a parent-first snapshot. Each `TreeNode::parent` points to an earlier **row index**. Each `TreeNode::id` holds a unique positive **object or folder ID**. The initial selection argument to `treeView(tree, treeNodes(objects), 1)` is a row index. During editing, read the stable ID via `selectedTreeId(tree)`.

## 3. Send tree selection to the inspector

Create a `ui::Form` for the hierarchy. Its `onChange` callback receives the tree's `FormView&`. Record the selection first, then look up the other panel's live form on the UI thread.

```cpp
selected = view.selectedTreeId(tree);
auto* inspector = workspace.form(inspectorPanel);
if (!inspector) return;
```

Look up `selected` in the map. Load the name with `setText` and visibility with `setChecked`. For the folder or an empty selection, clear and disable both editors. Initialize the inspector from the selected Camera when constructing its form, so both panels agree before the first user event.

## 4. Send property edits back to the model

The second form uses a `propertyGrid` with a `textField` for Name and a `checkBox` for Visible. In its `onChange`, resolve the current object by `selected`. A checkbox edit updates the object's boolean directly. A name edit also changes what the tree displays:

1. Read `view.text(nameField)`. Return if it already equals the model name. Loading a text editor can trigger a change notification.
2. Copy the small model to `next` and change the name there. Call `workspace.form(hierarchyPanel)->setTreeNodes(tree, treeNodes(next))` after checking the form pointer.
3. If the update succeeds, swap `next` into the live model. If it fails, restore the previous field text. The keyed update preserves selection and expanded branches, and it does not fire another tree selection event.

An empty name appears as **(unnamed)** in the tree. The field keeps the empty value so the user can continue typing. For more property types, see the [scene editor's numeric and color fields](../examples/object_properties.hpp).

## 5. Register the panels and start the workspace

```cpp
if (!workspace.addPanel({hierarchyPanel, L"Objects", std::move(hierarchy)}) ||
    !workspace.addPanel({inspectorPanel, L"Inspector", std::move(inspector)})) return 1;
return workspace.run({{hierarchyPanel}, {inspectorPanel}});
```

Each inner group starts in its own native window. Use `{{hierarchyPanel, inspectorPanel}}` to start as two tabs in one window. Panel IDs identify mounted forms across moves. The callbacks and model stay alive until `run()` returns. See the [workspace API](../include/xn/dock.hpp) for programmatic docking and the [docking guide](docking.md) for layout persistence.

## 6. Verify the result

1. Select **Key light**, type **Rim light** into Name and check **Show object**. The selected tree row immediately reads **Rim light**.
2. Select **Scene**. The inspector clears and disables both fields. Select **Rim light** again. The new name and checked state return.
3. Drag the **Inspector** tab over **Objects**. Release on the right arrow of the docking guide. Select **Camera** in the tree and rename it **Orbit camera**. Switch between the two objects to check that each retains its own values.
4. Double-click the docked **Inspector** tab to float it again. Select **Rim light** and confirm the floating inspector follows the selection.

To run the native interaction test, configure the full repository from its root:

```powershell
cmake -S . -B build/check -G "Visual Studio 17 2022" -A x64 -DXN_BUILD_EXAMPLES=ON -DBUILD_TESTING=ON
cmake --build build/check --config Release --target XnObjectInspector xn_property_grid_test
ctest --test-dir build/check -C Release -R "^object_inspector_walkthrough_windows$" --output-on-failure --no-tests=error
```
