# XnWidgets

A compact C++17 desktop UI library with a declarative widget tree, native windows and optional docking. The public widget and theme descriptions live in `include/xn`. The library uses Win32, X11 and AppKit directly.

For agent-assisted tool development, start with the [API and example map](AGENTS.md) or [build a Windows table tool](docs/build-a-tool.md).

## Platform support in 0.12.0

| Platform | Available |
| --- | --- |
| Windows 10/11 | Widget catalog, settings, stand-alone splitters and docking between top-level windows with optional layout persistence. |
| Linux (X11 or XWayland) | Top-level windows and interactive forms with a column of labels and buttons. X11 handles events and Xft draws UTF-8 text. |
| macOS | Top-level windows and the same form API using AppKit text fields and buttons on the main thread. |

[XnBasic](examples/basic.cpp) uses the same source on all three platforms. Click **Add one** to change the label and window title, then **Close**. Link the `xn_ui` target to use `Form`, `column`, `label`, `button` and `FormView` in your own program. The Linux and macOS backends currently accept one column of text labels and ordinary buttons. Other widget types or menus cause `run` to return an error. On these backends the default palette is light, with explicit light and dark palettes available.

## Try the demos

Download the archive for your platform from [Releases](https://github.com/hutler/XnWidgets/releases). The Linux archive is built on Ubuntu 24.04 and uses the system X11 and Xft libraries. The macOS archive targets Apple Silicon. Both include `XnBasic` and `XnPlatformDemo`. On Windows x64, extract the ZIP and open one of the programs below.

| Program | Try |
| --- | --- |
| `XnBasic` | Try the same two-button counter as on Linux and macOS. |
| `XnGallery` | On **Коллекции**, select a document in the 100,000-row virtual table. **Добавить…** inserts after the selection, **Изменить…** edits the name and status, and **Удалить** removes the selected document. Edits live for this session. On **Свойства**, edit a name, numeric scale, visibility and color. |
| `XnSettings` | Adjust the scale with the slider or numeric field. Select the custom theme on the appearance tab to change its accent color. Apply saves preferences for the demos. |
| `XnSplitter` | Drag a divider independently of the docking system. |
| `XnTools` | In **Граф**, double-click **Обработка** to edit the signal chain inside. Click **Назад** or press Backspace to return. Right-click to add a node at either level. In **Секвенсер**, drag a clip by its center to move it or by its ends to trim it. |
| `XnNotes` | Dock **Сведения** beside **Черновик** and drag the divider, or put both panels in one tab group. Close the main window and reopen Notes to restore your layout. You can also leave a panel floating on another monitor. Note text and title live for the current session. |
| `XnWidgets` | In **Иерархия**, select **Сцена** to add a top-level object or select an object to add a child. Use **Добавить**, **Переименовать…** and **Удалить** to edit the tree. Open **Инспектор** to edit the same object's name, scale, visibility and color. Edits live for the current session. |

To detach **Инспектор** from a combined window, drag its tab into the center of its own pane and release. This also works when the window is maximized. You can also drop the tab outside the workspace or double-click it to detach.

To dock **Инспектор** on the right, drag its tab over **Сцена**. A cross appears in the receiving pane. Point at the right arrow and release when the outline frames the intended area. The other arrows split left, above or below. The center adds a tab. Tab drags also accept the pane edges and tab strip as drop targets.

You can also drag a floating single-panel window by its title bar. Release on a target in the cross to dock, or away from the cross to place the window normally. The floating window becomes translucent during the drag. Press **Esc** to cancel.

## Docking in your own Windows app

Link the CMake target `xn_workspace` and include `<xn/dock.hpp>`. Register each panel with a positive ID, a tab title and either a widget form or a custom-painted surface. Widget IDs are local to each form. This example starts two independent windows.

```cpp
#include "xn/dock.hpp"

int main() {
    xn::dock::Workspace workspace(L"My app");
    xn::ui::Form editor, properties;
    editor.content = xn::ui::multilineField(1, L"Draft");
    properties.content = xn::ui::textField(1, L"Untitled");
    if (!workspace.addPanel({10, L"Editor", std::move(editor)}) ||
        !workspace.addPanel({20, L"Properties", std::move(properties)})) return 1;
    return workspace.run({{10}, {20}});
}
```

`run()` opens all panels as tabs in registration order. For an explicit layout, list each panel exactly once. During a UI callback, `workspace.dockPanel(20, 10, xn::dock::Placement::right)` splits the editor and places Properties on its right. `floatPanel(20)` detaches it. `form(20)` accesses the same live controls after either operation. By default, closing a host returns its panels to another open host. Closing the last window ends the session.

To remember a layout, call `workspace.setLayoutFile(path)` before `run()` and keep panel IDs stable across releases. With persistence enabled, closing the first window saves the whole workspace and ends the session. Closing a floating window returns its panels to another host. The next launch restores tab order and selection, split directions and proportions, monitor placement, normal window sizes and maximized state. If a monitor is missing, its windows move onto the primary work area at the current DPI.

The path belongs to the application. Notes uses `%LOCALAPPDATA%\XnWidgets\Notes\layout.xndock`. The workspace creates the parent directory and replaces the file atomically on save. A failed save makes `run()` return a nonzero result. A missing, invalid or entirely obsolete layout opens the initial windows passed to `run()`. Removed panels are pruned and new panels join the first tab group of the main host.

In Notes, choose **Вид → Сведения** in either window to hide or show the details panel. Try hiding it after docking it on the right and moving the divider. Close the main window, launch Notes again and toggle **Сведения** to restore the previous split. Floating panels also remember their window position. **Вид → Сбросить раскладку** restores the two original windows and keeps the current session’s edits.

To expose these commands in another application, call `workspace.setViewMenu(L"View", {20}, L"Reset layout")` after registering your panels and before `run()`. During the session, `setPanelVisible(id, visible)`, `isPanelVisible(id)` and `resetLayout()` provide the same operations through the API. An inactive tab still counts as visible. A hidden panel keeps its place in the saved layout and its form stays available for in-session updates. Layouts saved by version 0.7.0 are supported.

To try an independent CMake project, build the [Notes example](examples/notes/main.cpp) directly from the repository root.

```sh
cmake -S examples/notes -B build-notes
cmake --build build-notes --config Release
```

Its [CMake file](examples/notes/CMakeLists.txt) consumes XnWidgets with `add_subdirectory` and links only `xn_workspace`. The workspace API uses portable C++ types. The native workspace backend in this release is available on Windows.

## Optional editor extensions

The C++17 targets `xn_nodes` and `xn_sequencer` can be linked separately. Both use the header-only `xn_surface` contract. `xn_workspace` displays their panels on Windows. The models and edit gestures are also built and tested on Linux and macOS. A consumer linking only `xn_workspace` builds neither editor. See the [two-panel application](examples/tools.cpp).

```cmake
set(XN_BUILD_EXAMPLES OFF)
set(BUILD_TESTING OFF)
add_subdirectory(path/to/XnWidgets xnwidgets)
target_link_libraries(my_editor PRIVATE xn_workspace xn_nodes)
```

An application owns the model and its editor for the lifetime of the panel. Register a node type with named, typed sockets, call `Graph::add` to create instances, then pass `editor.surface()` as a panel’s content. Node, socket and link IDs remain stable as users edit. Connections join compatible outputs and inputs. Each input accepts one connection. `Editor::onEdit` reports completed changes. On double-click, the editor opens a nested graph or calls `onOpen(id)` for an ordinary node in `currentGraph()`.

Set `NodeType::ownsSubgraph` to give each instance its own child graph. The child starts with the parent's current type catalog, so it can also contain nested graphs. IDs and connections are local to each graph.

```cpp
xn::nodes::Graph graph;
graph.registerType({L"Value", {}});
graph.registerType({L"Group", {}, true});
const auto group = graph.add(L"Group", {40, 20});
graph.subgraph(group)->add(L"Value", {20, 20});
```

Double-click a group or select it and press Enter to open it. The path at the top shows the current level. The Back button or Backspace returns one level and restores the parent's pan, zoom and selection. Applications can call `Editor::openSubgraph(id)` and `goBack()` to navigate programmatically.

| Action | Graph | Sequencer |
| --- | --- | --- |
| Create | Right-click and choose a registered type | Double-click an empty track at the desired frame |
| Edit | Drag nodes. Connect two sockets. Double-click a wire to insert a reroute, then drag the point. | Drag the middle of a clip to move it between frames or tracks. Drag either edge to trim. |
| Navigate | Middle-drag to pan. Wheel to zoom at the pointer. Home restores the initial view. | Click or drag the ruler to scrub. Arrow keys step one frame. Middle-drag to pan, wheel to zoom, Shift+wheel to scroll tracks. |
| Selection | Shift-click extends selection, Ctrl+G adds a group comment. Ctrl+C/X/V copy, cut and paste the selected subgraph. | Click a clip to select it. |
| Cancel or delete | Esc cancels the gesture. Delete removes selected nodes or a link. | Esc cancels the gesture. Delete removes the selected clip. |

Pass the same `nodes::Fragment` clipboard to two node editors to copy between their graphs. Pasting a group creates an independent copy of its entire hierarchy. `Graph::snapshot` and `restore` exchange socket definitions, IDs, positions, connections, bend points and comments at every level. For UTF-8 JSON files, enable `XN_BUILD_NODE_JSON` and install the CMake package `nlohmann_json` 3.11 or newer. Link `xn_nodes_json` and call `nodes::writeJson(stream, graph)` or `nodes::readJson(stream, graph)` from `<xn/extensions/nodes_json.hpp>`. Graphs that declare subgraph types use format version 2. Flat documents from version 1 remain supported. An invalid document leaves the current graph intact.

To write another extension, link `xn_surface`, include `<xn/surface.hpp>` and return a `dock::Surface` with paint and input callbacks. The host supplies the theme, clips drawing to the panel, converts coordinates to logical pixels and captures the pointer for a handled press. Release commits a gesture. A cancel event lets the extension discard its preview when focus or capture is lost. Right-click commands can be supplied through `Surface::contextMenu`. The [node editor](extensions/nodes/editor.cpp) and [sequencer](extensions/sequencer/sequencer.cpp) illustrate the contract. Their interaction designs draw on [VisualNodeSystem](https://github.com/Azzinoth/VisualNodeSystem) and [ImSequencer](https://github.com/CedricGuillemet/ImGuizmo#imsequencer).

## Build from source

Use CMake 3.20 or newer with a C++17 compiler. Install Xcode on macOS, Visual Studio with Desktop development with C++ on Windows, or `pkg-config libx11-dev libxft-dev` and a compiler on Ubuntu.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Visual Studio places the example executables in `build/Release/`. On Linux and macOS with a single-config generator, run `./build/XnBasic`. Linux tests require a display. Install `xdotool` to enable the interactive counter test. For headless Linux install `xvfb` and `xauth`, then use `xvfb-run -a ctest --test-dir build --output-on-failure`.

The full Windows widget API is illustrated in [settings.cpp](examples/settings.cpp) and [gallery.cpp](examples/gallery.cpp). The `xn_ui_model`, `xn_theme` and `xn_dock` CMake targets can be used individually.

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

On Windows, `ctest --test-dir build -C Release -R dock_mixed_dpi -V` exercises Inspector docking and detaching in both directions. It reads the effective DPI of actual windows on the active monitors and skips when all screens have the same DPI. The test runs on a private desktop and leaves Windows display settings to the user.

## License

[MIT](LICENSE)
