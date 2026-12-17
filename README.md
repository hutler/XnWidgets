# XnWidgets

XnWidgets is an AI-first C++17 library for building native desktop tools. A coding agent can start with a working example, declare a form in C++, and run a test that exercises the resulting window. The library uses Win32, X11/Xft and AppKit directly.

## Features

- **File dialogs.** Choose a local file or folder, revisit recent folders, filter by extension and confirm replacements in a themed form. [File chooser guide](docs/file-dialogs.md)
- **Vector artwork.** Draw and pick Bézier paths, edit anchors, and load or export static SVG. The renderer, SVG support and path editor are separate optional targets. [Vector Studio](docs/vector-studio.md)
- **Editable virtual cells.** Edit text, numbers, check boxes and choices by row ID. Keep invalid drafts open with a reason and move between fields with Tab. [Table example](docs/input-and-testing.md#edit-a-virtual-table)
- **Canvas and input.** [Repaint one canvas or a rectangle](docs/surface-repaint.md) at fractional DPI. Draw transparent icons, ellipses, polygons and dashed paths. Bind physical keys across layouts, pan with Space and route file drops to a panel or its workspace, including floating windows. [Input Lab](docs/input-and-testing.md) · [Standalone example](examples/workspace-input)
- **Headless UI tests.** [Float and redock panels, route shortcuts and restore layouts](docs/workspace-testing.md) without a window server. [Navigate documents by keyboard](docs/workspace-testing.md#navigate-documents-with-arrow-keys), [exercise tree actions by ID](docs/tree-view.md#test-a-mounted-tree), [test TSV through a mounted table](docs/table-tools.md#test-a-mounted-table-without-a-clipboard) and compare focus, bounds, clipping and raster output at fixed DPI. [Testing guide](docs/input-and-testing.md#test-without-a-window-server)
- **Asset and inspector controls.** Choose assets with previews, search a list, browse folder paths and edit tags, keyboard shortcuts and linked vector components. [Control Lab](docs/control-lab.md)
- **Interactive previews.** Inspect RGBA images, drag numeric values, prioritize status items and attach actions to timed notifications. [Surface controls](docs/control-lab.md#surface-controls)

- **Local automation by ID.** Expose selected panels, fields and commands to an agent. Run the same selection, rename, undock and Undo scenario on a model and in a native inspector. [Automation guide](docs/automation.md)
- **Bounded thumbnails.** Prioritize visible tiles, combine repeated requests and discard obsolete replies after a folder, resource or DPI change. Try the 10,000-asset library in [Content Browser](docs/thumbnails.md).
- **Selective static linking.** A simple form can leave out both row collections and asset tiles. The widget factories link their native controls automatically. [How to check a build](docs/authoring-widgets.md#keep-optional-controls-out-of-simple-forms)
- **Shared commands.** Describe an action once for menus, toolbar buttons and workspace shortcuts. Switch documents, update checkmarks and disable unavailable commands across floating windows. Rebind handlers by ID and release them when a document closes. [Command catalog](docs/commands.md)
- **Command palette.** Press Ctrl+P in Studio Menus, search in English or Russian and choose a command with the arrow keys. Escape returns to the previous text insertion point. [Palette guide](docs/command-palette.md)
- **Multi-window docking.** Drag panels between windows and monitors with drop previews. Restore tabs, split sizes, floating windows and hidden panels after a restart. [Docking guide](docs/docking.md)
- **Forms and widgets.** Compose rows, columns, fixed-column grids and wrapping rows inside tabs, scroll areas and collapsible sections. Resize adjacent panes with a standalone splitter. Edit text, numbers, selections and colors in standalone windows or dock panels. [Settings](examples/settings.cpp) · [Splitter](examples/splitter.cpp)
- **Property inspectors and virtual tables.** Organize properties in collapsible categories, choose a layer for [multiple objects](docs/multi-edit.md), undo the group with Ctrl+Z and restore the tree position when reopening a tool. Query visible table cells on demand, update rows by stable ID and [copy or paste rectangular TSV blocks](docs/table-tools.md) with validation before any write. [Object Inspector](examples/object-inspector) · [100,000-row gallery](examples/gallery.cpp)
- **Asset tiles and object trees.** Double-click a tile’s name to rename it or its preview to open the asset. Browse on-demand thumbnails, box-select tiles and drag the group. Stable IDs preserve selection when the list changes. Select a range in a [form tree](docs/tree-view.md), drag it into a branch or press F2 to rename a node. [Asset tiles](docs/asset-tiles.md) · [Object trees](docs/keyed-tree.md)
- **Editor extensions.** Build nested node graphs, move and trim sequencer clips, edit Bézier curves and gradients, or drag range handles. [Nodes and sequencer](docs/editor-extensions.md) · [Curve Studio](docs/curve-tools.md)
- **Engine viewports and 3D handles.** Embed a native render target that survives undocking. Add translation, rotation and scale handles to an engine-owned viewport. [Viewport lifecycle](docs/native-viewport.md) · [3D gizmos](docs/engine-gizmo.md)
- **Themes and skins.** Set colors and per-widget styles, or supply artwork for buttons, fields and dock tabs. The bundled Cobalt skin runs on all three platforms. [Skin authoring guide](extensions/skins/README.md)
- **Live localization.** Switch interface languages while typing and preserve the document text, selection and caret, including in floating panels. [Localized Notes demo](docs/localization.md)
- **Workspace menus.** Add File, Edit and Tools beside View. Share toolbar icons, command IDs, checkmarks and enabled states across nested context menus and button popups. [Studio Menus](docs/studio-menus.md)
- **Document tabs.** Switch documents by ID from a tree, keep keyboard focus in the tree or return to the last editor. Drag tabs to reorder them. Mark unsaved changes, ask before closing and continue typing after Cancel. [Document tabs](docs/document-tabs.md)
- **Document commands.** Share undo and redo across panels, route keyboard shortcuts from floating windows and let the application prompt before closing an unsaved document. [Commands and close requests](docs/workspace-commands.md)

![The XnWidgets mascot touching a floating panel at her workbench](docs/assets/xnwidgets-mascot.jpg?v=2)

## Start here

| Goal | Open |
| --- | --- |
| Give a coding agent the project context | [Agent guide](AGENTS.md) — public headers, CMake targets, platform support and tests |
| Add a widget or author an extension | [Contributor walkthrough](docs/authoring-widgets.md) |
| Build a table tool from an empty directory | [Table walkthrough](docs/build-a-tool.md) — a complete application with an observable result |
| Build a dockable object inspector | [Step-by-step walkthrough](docs/build-a-dockable-inspector.md) — wire a tree selection to editable properties across windows |
| Try a native app without building | [Download the demos](https://github.com/hutler/XnWidgets/releases/latest) |

## What runs where

| Platform | Native backend and release demos |
| --- | --- |
| Windows 10/11 | Win32 controls and GDI. Windows x64 archive. |
| Linux | X11, including XWayland. Linux x86-64 archive built on Ubuntu 24.04. |
| macOS | AppKit. Apple Silicon and Intel archives. |

All three run Settings, Splitter, Gallery, Object Inspector and the docking workspace from the same application sources.

The [two-button counter](examples/basic.cpp) uses the same source on all three platforms. The node editor and sequencer have portable models and input handling. Their dockable demo, `XnTools`, runs on all three platforms. Right-click the graph to add a node, or use **Вид → Секвенсер** to toggle the timeline.

The [platform readiness assessment](docs/platform-readiness.md) describes the tested window lifecycle, rendering and monitor scenarios, and the current limits of each backend.

## Choose a module

| For your application | Link | Example |
| --- | --- | --- |
| Open, save as and folder selection | `xn_file_dialogs` | [Use a file dialog from a form or dock panel](docs/file-dialogs.md) |
| 2D paths and gradients, static SVG or interactive anchors | `xn_vector`, `xn_svg`, `xn_path_editor` | [Vector Studio guide](docs/vector-studio.md) |
| Wrapping asset tiles with group selection, drag and on-demand previews | `xn_ui`, `xn_workspace` for dock panels | [Content Browser](docs/asset-tiles.md) |
| Live translations and language packs | `xn_i18n`, optional `xn_i18n_json` | [Localize a dockable tool](docs/localization.md) and [Notes](examples/notes/main.cpp) |
| Forms and controls | `xn_ui` | [Settings](examples/settings.cpp) and [collection widgets](docs/collections.md) |
| Graphical skins for form buttons, toolbar buttons and dock tabs on all three platforms | `xn_skins` | [Author and validate a pack](extensions/skins/README.md) using the bundled Cobalt artwork |
| Dockable panels, cross-window drop guides and saved layouts | `xn_workspace` | [Standalone Notes application](examples/notes/CMakeLists.txt) and [docking guide](docs/docking.md) |
| Ten optional form and surface controls | [Choose targets](docs/control-lab.md#choose-only-the-targets-you-use) | [Control Lab](examples/control_lab.cpp) |
| Search field with Clear and Escape | `xn_search_field` | [Filter any collection](docs/search-field.md) |
| Mixed values and batch edits with one Undo | `xn_multi_edit` | [Group editing](docs/multi-edit.md) |
| Typed, validated inspector fields | `xn_properties` | [Dockable inspector](examples/object-inspector/main.cpp) |
| Native render targets and a UI-thread frame pump | `xn_workspace` | [Windows, X11 and AppKit viewport guide](docs/native-viewport.md) |
| Reorderable document tabs and per-document close decisions | `xn_document_tabs` and `xn_workspace` | [Document lifecycle](docs/document-tabs.md) |
| Workspace keyboard commands and unsaved-document prompts | `xn_workspace` | [Commands and close requests](docs/workspace-commands.md) |
| One action for a toolbar, popup, menu bar and shortcut | `xn_commands` and `xn_workspace` | [Command catalog](docs/commands.md) and [Studio Menus](examples/studio_menus.cpp) |
| Search available actions by caption, alias or section | `xn_command_palette` | [Command palette](docs/command-palette.md) |
| Inspect and drive selected actions by stable ID | `xn_automation` | [Local automation](docs/automation.md) |
| Cache tile previews within a pixel memory budget | `xn_thumbnails` | [Thumbnail queue and lifetime](docs/thumbnails.md) |
| Table range selection and transactional TSV paste | `xn_table_tools` | [Range API and demo](docs/table-tools.md) |
| Editable form tree with integer IDs and validated group moves | `xn_ui` | [Form trees](docs/tree-view.md) |
| Multi-select object tree with string keys and application-controlled drag/drop | `xn_keyed_tree` | [Cross-platform keyed tree](docs/keyed-tree.md) |
| Document undo and redo | `xn_history` | [Inspector walkthrough](docs/build-a-dockable-inspector.md) and [editor gestures](examples/tools.cpp) |
| Vector shapes on a canvas | `xn_drawing` | [Drawing and overlays](docs/input-and-testing.md#draw-an-overlay-or-a-shape) |
| In-memory workspaces, forms and raster tests | `xn_testing` | [Docking tests](docs/workspace-testing.md) · [Form and canvas tests](tests/public_api.cpp) |
| A custom-drawn panel | `xn_surface` for drawing and input, `xn_workspace` to host it | [Scene panel](examples/workspace.cpp) |
| A node graph or a timeline | `xn_nodes` or `xn_sequencer` | [Two-panel demo](examples/tools.cpp) and [extension API](docs/editor-extensions.md) |
| Easing curves, color gradients or a viewport range slider | `xn_curves`, `xn_gradient`, `xn_range_slider` | [Curve Studio and public APIs](docs/curve-tools.md) |
| Engine-rendered 3D translation, rotation and scale handles | `xn_gizmo` | [Viewport integration and standalone build](docs/engine-gizmo.md) |

## Try the demos

![XnShowcase catalog and interactive preview on Windows](docs/assets/showcase.png)

Extract the entire archive and start **XnShowcase** (`XnShowcase.exe` on Windows). Click a tile for a live preview, then double-click it or use **Открыть демо** to open the full example in its own window. Keep the companion programs and the Cobalt pack beside the gallery.

Use **Ctrl+F** to search in Russian or English, or **Ctrl+P** for the command palette. Try `подграф`, `slider`, `XnControlLab` or `gizmo`. Press Escape in the search field to clear the query. Drag a tab out to float a preview and choose **Галерея → Сбросить раскладку** to bring it back. The previews keep their state while you switch sections. Full examples have their own state and persistence.

| Program | Try |
| --- | --- |
| [`XnShowcase`](examples/showcase) | Explore the whole collection from one window. Build the target to include companion apps. Run `XnShowcase --check` to exercise the catalog, search, live controls and layout reset. |
| [`XnVectorStudio`](examples/vector_studio.cpp) | Drag the river's anchors, try the pen, then save an SVG and open it again. |
| [`XnRepaint`](examples/repaint.cpp) | Move the pointer across two canvases. Watch the paint counts and the size of each update. |
| [`XnInputLab`](examples/input_lab.cpp) | Resize with brackets, zoom with +/−, pan with Space and drag, or drop files on panels and tabs. |
| `XnBasic` | Try the same two-button counter as on Linux and macOS. |
| `XnTextInspector` | Select part of **Name**, drag the **Inspector** tab outside the window, then type. The selection is replaced and **Object** shows the updated name. Dock the panel again to continue editing. |
| `XnToolbar` | Click the plus to increment the counter or the curved arrow to reset it. Hover to see the command descriptions. [Toolbar API](docs/collections.md#icon-toolbars) |
| `XnNestedForm` | Narrow the form to resize both field columns. Tab through Name, Folder, Preview and Close. Shift+Tab reverses the order. Preview shows the entered path in the title. |
| `XnContentBrowser` | Click **Oak**, Shift-click **Crate**, then Ctrl-click **Steel** (⌘-click on macOS) to leave Oak and Crate selected. Refresh the list and drag either tile onto **Arch** to move both before it. |
| `XnCurveStudio` | Drag a Bézier handle, double-click the gradient to add a color stop, then drag the preview range handles. |
| `XnSkinPreview` | Switch between Cobalt and the base theme, change the form scale, then open the dock preview to drag a skinned tab between windows. |
| `XnGizmo` | Move, rotate and scale a box using 3D handles. Switch to local axes after rotating, or enable snapping. |
| `XnControlLab` | Open **Amber** for asset tiles, search **Glass 1** in Russian or English, edit linked XYZ fields and drag **Opacity**. Try **Run preview** and cancel or retry from the notification. |
| `XnObjectInspector` | Choose **Group...**, check **Camera**, **Key light** and **Set dressing**, then choose **Edit group**. Choose **Display → Layer → Overlay**. Press **Ctrl+Z** once to restore each original layer. Choose **Single** to return to the tree. Type **prop 27** in **Search by name** to see both matching props with their parent branches. Press **Esc** or choose **Clear** to restore your previous selection, open branches and scroll position. |
| `XnGallery` | On **Коллекции**, drag across document names and statuses in the 100,000-row virtual table. Use Shift+arrows and Ctrl+C/V (⌘ on Mac). Try [a rejected paste](docs/table-tools.md#try-the-catalog). **Добавить…** inserts after the selection, **Изменить…** edits the name and status, and **Удалить** removes the selected document. Edits live for this session. On **Свойства**, edit a name, numeric scale, visibility and color. |
| [`XnDocumentTabs`](examples/document_tabs.cpp) | Edit the first document, drag a background tab ahead of it, then close the modified tab and press Esc. Reopen saved pages through **Вид**. This demo keeps saved copies in memory until exit. |
| [`XnStudioMenus`](examples/studio_menus.cpp) | Switch between Workshop (Ctrl+1) and read-only Reference (Ctrl+2). Try Ctrl+T to create a texture, Ctrl+L to toggle Large Tiles and Ctrl+0 to close. Right-click a tile for **New Asset** or search with Ctrl+P. [Try the workflow](docs/commands.md#switch-documents). |
| `XnSettings` | Edit the window title and scale in **Общие**, then change the theme and accent in **Оформление**. Shrink the window and scroll either page. Switch back to see the draft and click **Применить** to save. Drag the scale slider or enter a fractional percentage in the numeric field. Apply and reopen to restore it. Select a theme from the drop-down list to preview its colors. Apply and reopen to restore the selection and palette. In **Своя**, use the color picker to preview the accent. On Linux and macOS, drag an RGB channel or enter an exact hex value. **Применить** saves the accent for the next launch. |
| `XnSplitter` | Drag a divider independently of the docking system. |
| `XnTools` | In **Граф**, double-click **Обработка** to edit the signal chain inside. Click **Назад** or press Backspace to return. Right-click to add a node at either level. In **Секвенсер**, drag a clip by its center to move it or by its ends to trim it. |
| `XnNotes` | On any platform, dock **Сведения** beside **Черновик**. Select part of the title, drag the tab out and keep typing. Move the floating window, close the main window and relaunch to restore its position. **Вид → Сведения** also remembers a hidden panel. Note text and title live for the current session. |
| `XnWidgets` | In **Иерархия**, click **Платформа** and Ctrl-click **Точка старта** (⌘ on Mac). Drag either selected row onto **Окружение**. Shift-click selects a range. Select one row and press **F2** to rename it, **Enter** to accept or **Esc** to cancel. Check the name in **Инспектор**. Edits live for the current session. |

## Build from source

Use CMake 3.20+ with a C++17 compiler. Install Desktop development with C++ in Visual Studio on Windows, Xcode on macOS, or `pkg-config libx11-dev libxft-dev` and a compiler on Ubuntu.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure --no-tests=error
```

With Visual Studio, launch `build/Release/XnGallery.exe`. With a single-config generator on Linux or macOS, launch `./build/XnGallery`. For headless Linux tests, install `xvfb`, `xauth` and `xdotool` and run `xvfb-run -a ctest --test-dir build --output-on-failure`.

## License

[MIT](LICENSE)
