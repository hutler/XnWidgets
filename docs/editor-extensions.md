# Optional editor extensions

`XnTools` runs on Windows, Linux/X11 and macOS. Right-click an empty spot in the graph and select a node type to create it there. Choose **Вид → Секвенсер** to hide or return the timeline. On macOS **Вид** appears in the application menu bar while a workspace window is active. On X11 each window has its own menu bar. Escape dismisses an open menu.

The tools demo uses a single document history for the graph and sequencer. Press Ctrl+Z or Ctrl+Y in either panel to undo or redo the latest edit. A completed drag records one change and Escape discards its preview. The demo retains up to 100 edits and shares model snapshots between adjacent edits. For larger documents, use `xn::History::record(undo, redo)` with callbacks that keep only the changed IDs and values. [Example bindings](../examples/edit_history.hpp)

The C++17 targets `xn_nodes` and `xn_sequencer` can be linked separately. Both use the header-only `xn_surface` contract. `xn_workspace` hosts painted panels on Windows, Linux/X11 and macOS. The models and edit gestures are also built and tested on Linux and macOS. A consumer linking only `xn_workspace` builds neither editor. See the [two-panel application](../examples/tools.cpp).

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

To write another extension, link `xn_surface`, include `<xn/surface.hpp>` and return a `dock::Surface` with paint and input callbacks. The host supplies the theme, clips drawing to the panel, converts coordinates to logical pixels and captures the pointer for a handled press. Release commits a gesture. A cancel event lets the extension discard its preview when focus or capture is lost. Right-click commands can be supplied through `Surface::contextMenu`. The [node editor](../extensions/nodes/editor.cpp) and [sequencer](../extensions/sequencer/sequencer.cpp) illustrate the contract. Their interaction designs draw on [VisualNodeSystem](https://github.com/Azzinoth/VisualNodeSystem) and [ImSequencer](https://github.com/CedricGuillemet/ImGuizmo#imsequencer).

To create a module or extend the form widget catalog, follow the [widget and extension authoring guide](authoring-widgets.md).
