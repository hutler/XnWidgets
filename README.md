# XnWidgets

XnWidgets is an AI-first C++17 library for building native desktop tools. A coding agent can start with a working example, declare a form in C++, and run a test that exercises the resulting window. The library uses Win32, X11/Xft and AppKit directly.

## Features

- **Multi-window docking.** Drag panels between windows and monitors with drop previews. Restore tabs, split sizes, floating windows and hidden panels after a restart. [Docking guide](docs/docking.md)
- **Forms and widgets.** Nest rows and columns of fields and buttons in windows or dock panels. Organize forms with tab pages, titled groups and vertical scroll areas. Growing children share spare space. Tab and Shift+Tab follow declaration order. Color pickers, drop-down lists, sliders and numeric fields with step buttons work on all three platforms. The Windows widget set also includes property grids and virtual tables. [Windows gallery](examples/gallery.cpp)
- **Asset tiles and object trees.** Double-click a tile’s name to rename it or its preview to open the asset. Browse on-demand thumbnails, box-select tiles and drag the group. Stable IDs preserve selection when the list changes. Object trees also support moving several nodes together. [Asset tiles](docs/asset-tiles.md) · [Object trees](docs/keyed-tree.md)
- **Editor extensions.** Build nested node graphs, move and trim sequencer clips, edit Bézier curves and gradients, or drag range handles. [Nodes and sequencer](docs/editor-extensions.md) · [Curve Studio](docs/curve-tools.md)
- **Engine viewports and 3D handles.** Embed a native render target that survives undocking. Add translation, rotation and scale handles to an engine-owned viewport. [Viewport lifecycle](docs/native-viewport.md) · [3D gizmos](docs/engine-gizmo.md)
- **Themes and skins.** Set colors and per-widget styles, or supply artwork for buttons, fields and dock tabs. The bundled Cobalt skin runs on all three platforms. [Skin authoring guide](extensions/skins/README.md)
- **Live localization.** Switch interface languages while typing and preserve the document text, selection and caret, including in floating panels. [Localized Notes demo](docs/localization.md)
- **Workspace menus.** Add File, Edit and Tools beside View. Use the same command IDs, checkmarks and enabled states in nested tile menus and button popups. [Studio Menus](docs/studio-menus.md)
- **Document commands.** Share undo and redo across panels, route keyboard shortcuts from floating windows and let the application prompt before closing an unsaved document. [Commands and close requests](docs/workspace-commands.md)

![The XnWidgets mascot touching a floating panel at her workbench](docs/assets/xnwidgets-mascot.jpg?v=2)

## Start here

| Goal | Open |
| --- | --- |
| Give a coding agent the project context | [Agent guide](AGENTS.md) — public headers, CMake targets, platform support and tests |
| Add a widget or author an extension | [Contributor walkthrough](docs/authoring-widgets.md) |
| Build a Windows tool from an empty directory | [Table walkthrough](docs/build-a-tool.md) — a complete application with an observable result |
| Build a dockable object inspector | [Step-by-step walkthrough](docs/build-a-dockable-inspector.md) — wire a tree selection to editable properties across windows |
| Try a native app without building | [Download the demos](https://github.com/hutler/XnWidgets/releases/latest) |

## What runs where

| Platform | Native UI in 0.34.0 |
| --- | --- |
| Windows 10/11 | Forms, themes, menus, property grids, trees and virtual tables. Dock panels between top-level windows and monitors, then save and restore the layout. |
| Linux (X11 or XWayland) | Standalone and docked forms with labels, buttons, icon toolbars, asset tiles and single-line or multiline text editing. Workspaces also host X11 render targets, painted surfaces and multi-select trees, and persist dock layouts. |
| macOS | The same standalone and docked form controls, with AppKit text editing. Workspaces also host NSView render targets, painted surfaces and multi-select trees, and persist dock layouts. |

The [two-button counter](examples/basic.cpp) uses the same source on all three platforms. The node editor and sequencer have portable models and input handling. Their dockable demo, `XnTools`, runs on all three platforms. Right-click the graph to add a node, or use **Вид → Секвенсер** to toggle the timeline.

The [platform readiness assessment](docs/platform-readiness.md) describes the tested window lifecycle, rendering and monitor scenarios, and the current limits of each backend.

## Choose a module

| For your application | Link | Example |
| --- | --- | --- |
| Wrapping asset tiles with group selection, drag and on-demand previews | `xn_ui`, `xn_workspace` for dock panels | [Content Browser](docs/asset-tiles.md) |
| Live translations and language packs | `xn_i18n`, optional `xn_i18n_json` | [Localize a dockable tool](docs/localization.md) and [Notes](examples/notes/main.cpp) |
| Forms and controls | `xn_ui` | [Settings](examples/settings.cpp) and [collection widgets](docs/collections.md) |
| Graphical skins for form buttons, toolbar buttons and dock tabs on all three platforms | `xn_skins` | [Author and validate a pack](extensions/skins/README.md) using the bundled Cobalt artwork |
| Dockable panels, cross-window drop guides and saved layouts | `xn_workspace` | [Standalone Notes application](examples/notes/CMakeLists.txt) and [docking guide](docs/docking.md) |
| Typed, validated inspector fields | `xn_properties` | [Dockable inspector](examples/object-inspector/main.cpp) |
| Native render targets and a UI-thread frame pump | `xn_workspace` | [Windows, X11 and AppKit viewport guide](docs/native-viewport.md) |
| Workspace keyboard commands and unsaved-document prompts | `xn_workspace` | [Commands and close requests](docs/workspace-commands.md) |
| Multi-select object tree and application-controlled drag/drop | `xn_keyed_tree` | [Cross-platform keyed tree](docs/keyed-tree.md) |
| Document undo and redo | `xn_history` | [Inspector walkthrough](docs/build-a-dockable-inspector.md) and [editor gestures](examples/tools.cpp) |
| A custom-drawn panel | `xn_surface` for drawing and input, `xn_workspace` to host it | [Scene panel](examples/workspace.cpp) |
| A node graph or a timeline | `xn_nodes` or `xn_sequencer` | [Two-panel demo](examples/tools.cpp) and [extension API](docs/editor-extensions.md) |
| Easing curves, color gradients or a viewport range slider | `xn_curves`, `xn_gradient`, `xn_range_slider` | [Curve Studio and public APIs](docs/curve-tools.md) |
| Engine-rendered 3D translation, rotation and scale handles | `xn_gizmo` | [Viewport integration and standalone build](docs/engine-gizmo.md) |

## Try the demos

On Windows x64, extract the release ZIP and run an executable. The Linux x86-64 and Apple Silicon archives include `XnBasic`, `XnToolbar`, `XnTextInspector`, `XnNotes`, `XnPlatformDemo`, `XnCurveStudio`, `XnGizmo` and `XnTools`. The Linux binaries are built on Ubuntu 24.04 with X11, Xft and RandR.

| Program | Try |
| --- | --- |
| `XnBasic` | Try the same two-button counter as on Linux and macOS. |
| `XnTextInspector` | Select part of **Name**, drag the **Inspector** tab outside the window, then type. The selection is replaced and **Object** shows the updated name. Dock the panel again to continue editing. |
| `XnToolbar` | Click the plus to increment the counter or the curved arrow to reset it. Hover to see the command descriptions. [Toolbar API](docs/collections.md#icon-toolbars) |
| `XnNestedForm` | Narrow the form to resize both field columns. Tab through Name, Folder, Preview and Close. Shift+Tab reverses the order. Preview shows the entered path in the title. |
| `XnContentBrowser` | Click **Oak**, Shift-click **Crate**, then Ctrl-click **Steel** (⌘-click on macOS) to leave Oak and Crate selected. Refresh the list and drag either tile onto **Arch** to move both before it. |
| `XnCurveStudio` | Drag a Bézier handle, double-click the gradient to add a color stop, then drag the preview range handles. |
| `XnSkinPreview` | Switch between Cobalt and the base theme, change the form scale, then open the dock preview to drag a skinned tab between windows. |
| `XnGizmo` | Move, rotate and scale a box using 3D handles. Switch to local axes after rotating, or enable snapping. |
| `XnObjectInspector` | Type **prop 27** in **Search by name** to see both matching props with their parent branches. Choose **Clear** to restore your previous selection, open branches and scroll position. |
| `XnGallery` | On **Коллекции**, select a document in the 100,000-row virtual table. **Добавить…** inserts after the selection, **Изменить…** edits the name and status, and **Удалить** removes the selected document. Edits live for this session. On **Свойства**, edit a name, numeric scale, visibility and color. |
| `XnStudioMenus` | Right-click a tile and open New Asset. Try the Tools menu from a floating Content Browser. |
| `XnSettings` | Edit the window title and scale in **Общие**, then change the theme and accent in **Оформление**. Shrink the window and scroll either page. Switch back to see the draft and click **Применить** to save. Drag the scale slider or enter a fractional percentage in the numeric field. Apply and reopen to restore it. Select a theme from the drop-down list to preview its colors. Apply and reopen to restore the selection and palette. In **Своя**, use the color picker to preview the accent. On Linux and macOS, drag an RGB channel or enter an exact hex value. **Применить** saves the accent for the next launch. |
| `XnSplitter` | Drag a divider independently of the docking system. |
| `XnTools` | In **Граф**, double-click **Обработка** to edit the signal chain inside. Click **Назад** or press Backspace to return. Right-click to add a node at either level. In **Секвенсер**, drag a clip by its center to move it or by its ends to trim it. |
| `XnNotes` | On any platform, dock **Сведения** beside **Черновик**. Select part of the title, drag the tab out and keep typing. Move the floating window, close the main window and relaunch to restore its position. **Вид → Сведения** also remembers a hidden panel. Note text and title live for the current session. |
| `XnWidgets` | In **Иерархия**, select **Сцена** to add a top-level object or select an object to add a child. Use **Добавить**, **Переименовать…** and **Удалить** to edit the tree. Open **Инспектор** to edit the same object's name, scale, visibility and color. Edits live for the current session. |

## Build from source

Use CMake 3.20+ with a C++17 compiler. Install Desktop development with C++ in Visual Studio on Windows, Xcode on macOS, or `pkg-config libx11-dev libxft-dev` and a compiler on Ubuntu.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure --no-tests=error
```

With Visual Studio, launch `build/Release/XnGallery.exe`. With a single-config generator on Linux or macOS, launch `./build/XnBasic`. For headless Linux tests, install `xvfb`, `xauth` and `xdotool` and run `xvfb-run -a ctest --test-dir build --output-on-failure`.

## License

[MIT](LICENSE)
