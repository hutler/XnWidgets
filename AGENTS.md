# Building tools with XnWidgets

Start with the platform and interaction the tool needs. XnWidgets is a C++17 library with native backends. Applications declare a widget tree, own their data, and handle actions through public headers in `include/xn`.

The binary archives include this guide and both walkthroughs. The linked C++ files are in the [XnWidgets source repository](https://github.com/hutler/XnWidgets).

| What the tool needs | CMake target | Working example and contract |
| --- | --- | --- |
| Check TSV validation, transaction counts and error coordinates on a mounted table | `xn_testing` and `xn_table_tools` | [In-memory range operations](docs/table-tools.md#test-a-mounted-table-without-a-clipboard), [contract test](tests/table_session.cpp) |
| Drive a mounted tree by ID and check document activation with arrow keys | `xn_testing` | [Tree actions](docs/tree-view.md#test-a-mounted-tree), [keyboard routing](docs/workspace-testing.md#navigate-documents-with-arrow-keys), [contract test](tests/tree_session.cpp) |
| Test docking, focus, shortcuts and layout persistence without opening windows | `xn_testing` | [WorkspaceSession](docs/workspace-testing.md), [runnable contract](tests/workspace_headless.cpp) |
| Repaint one canvas or a local rectangle after input | `xn_workspace` | [Surface invalidation and DPI](docs/surface-repaint.md), [two canvases](examples/repaint.cpp) |
| Route file drops across windows, bind physical keys or check C++ plugin compatibility | `xn_workspace` | [Standalone consumer](examples/workspace-input), [0.53 migration](docs/input-and-testing.md#upgrade-from-052-to-053), [version and ABI](include/xn/version.hpp) |
| Edit virtual cells, add tab icons, handle external files or keyboard events | `xn_ui` or `xn_workspace` | [Stable keys, editing, validation and input](docs/input-and-testing.md), [Input Lab](examples/input_lab.cpp) |
| Draw vector shapes or check layouts and pixels without opening windows | `xn_drawing`, `xn_testing` | [Painter and test session](docs/input-and-testing.md#test-without-a-window-server), [public API tests](tests/public_api.cpp) |
| A searchable gallery of all live examples | `XnShowcase` | [Catalog and search aliases](examples/showcase/catalog.hpp), [live previews](examples/showcase/showcase.cpp). Build the target and run `XnShowcase --check` with its neighboring demo binaries. |
| A window with labels, buttons and icon toolbars on Windows, Linux/X11 and macOS | `xn_ui` | [Counter](examples/basic.cpp), [icon toolbar](examples/toolbar.cpp), [widget API](include/xn/ui.hpp) |
| Select table ranges and validate an entire TSV block before committing | `xn_table_tools` | [Copy, paste and atomic transactions](docs/table-tools.md), [Catalog](examples/gallery.cpp) |
| Forms, editable properties, trees, virtual tables and dialogs | `xn_ui` | [Build a table tool from scratch](docs/build-a-tool.md), [widget gallery](examples/gallery.cpp) |
| Colors and per-widget styles | `xn_ui` for forms, `xn_theme` for palette logic | [Theme types](include/xn/theme.hpp), [settings](examples/settings.cpp) |
| Dockable text forms, multiple native windows and saved layouts on all three platforms | `xn_workspace` | [Standalone Notes project](examples/notes/CMakeLists.txt), [portable text inspector](examples/text_inspector.cpp), [docking guide](docs/docking.md), [workspace API](include/xn/dock.hpp) |
| Activate a document by ID from a tree, reorder tabs, save, discard or cancel | `xn_document_tabs` and `xn_workspace` | [Tree focus and close decisions](docs/document-tabs.md#switch-from-a-tree), [native editor](examples/document_tabs.cpp) |
| Workspace menus, nested context actions and button popups | `xn_workspace` | [Command menu contract](docs/studio-menus.md), [Studio Menus](examples/studio_menus.cpp) |
| One catalog for menus, toolbars and global shortcuts | `xn_commands` and `xn_workspace` | [Bind and release document commands](docs/commands.md#change-handlers-without-rebuilding-the-workspace), [catalog API](include/xn/extensions/commands.hpp) |
| A searchable palette in a form or dock panel | `xn_command_palette` | [Bind Ctrl+P and test focus](docs/command-palette.md), [palette API](include/xn/extensions/command_palette.hpp) |
| Local agent actions and state verification by ID | `xn_automation` | [Register only intended operations](docs/automation.md), [Object Inspector scenario](examples/object-inspector/automation_scenario.hpp) |
| Bounded asynchronous tile previews | `xn_thumbnails` | [Connect an application queue](docs/thumbnails.md), [cache API](include/xn/extensions/thumbnails.hpp), [Content Browser](examples/content_browser.cpp) |
| A tree driving an editable inspector across dock panels | `xn_workspace` | [Build and test the dockable inspector](docs/build-a-dockable-inspector.md), [complete application](examples/object-inspector/main.cpp) |
| Asset tiles or searchable choice by ID | `xn_pickers` | [Form controls](docs/control-lab.md#form-controls), [Control Lab](examples/control_lab.cpp) |
| Linked vector, tags or shortcut capture | `xn_vector_edit`, `xn_tags`, `xn_shortcut_edit` | [Binding and input](docs/control-lab.md#form-controls) |
| Folder navigation, drag editing, image preview, status or notifications | `xn_breadcrumbs`, `xn_scrubber`, `xn_image_view`, `xn_status_bar`, `xn_toasts` | [Surface controls](docs/control-lab.md#surface-controls) |
| Text search with Clear and Escape | `xn_search_field` | [Connect a search field to a collection](docs/search-field.md) |
| Collapsible property categories, choices, mixed values and atomic group edits | `xn_multi_edit` | [Group editing and validation](docs/multi-edit.md), [public API](include/xn/extensions/multi_edit.hpp) |
| Bound inspector fields and shared undo | `xn_properties`, `xn_history` | [Typed bindings](include/xn/properties.hpp), [document history](include/xn/history.hpp), [walkthrough](docs/build-a-dockable-inspector.md) |
| Native viewport, document commands and quit decisions on Windows, Linux/X11 and macOS | `xn_workspace` | [Viewport lifecycle](docs/native-viewport.md), [commands and close requests](docs/workspace-commands.md) |
| An editable form tree with stable integer IDs, F2 and group moves | `xn_ui` or `xn_workspace` | [TreeOptions, selection and drop validation](docs/tree-view.md), [Hierarchy](examples/workspace.cpp) |
| A standalone tree that moves multiple string IDs together | `xn_keyed_tree` and `xn_workspace` | [Model and drag/drop contract](docs/keyed-tree.md) |
| Asset tiles in a dockable form on Windows, Linux/X11 and macOS | `xn_ui` or `xn_workspace` | [Content Browser and stable ID contract](docs/asset-tiles.md) |
| Russian/English captions and runtime language changes | `xn_i18n`, optional `xn_i18n_json` | [Localize a tool and validate plugin packs](docs/localization.md) |
| A new form widget or optional editor module | `xn_ui` or `xn_surface` | [Author a widget or extension](docs/authoring-widgets.md) |
| An easing curve, RGBA gradient or range selector | `xn_curves`, `xn_gradient`, `xn_range_slider` | [Curve Studio integration](docs/curve-tools.md) |
| 3D transform handles inside an engine-owned viewport | `xn_gizmo` | [World-space rays, overlay primitives and undo integration](docs/engine-gizmo.md) |
| Open a file, choose a directory or confirm a save path | `xn_file_dialogs` | [File picker contract and tests](docs/file-dialogs.md), [Vector Studio](examples/vector_studio.cpp) |
| Antialiased 2D paths, picking, SVG icons and anchor editing | `xn_vector`, optionally `xn_svg` or `xn_path_editor` | [Draw, import and edit a path](docs/vector-studio.md), [Vector Studio](examples/vector_studio.cpp) |
| A drawn, interactive panel or editor extension | `xn_surface` for the interface, `xn_workspace` to host it | [Canvas and input](include/xn/surface.hpp), [nodes and sequencer](examples/tools.cpp) |

## Conventions for generated applications

- Assign each interactive widget a positive ID unique within its form. Give dock panels persistent IDs when saving layouts. Give table rows and tree nodes stable object IDs that survive moves and insertions. Row indices represent current positions.
- Construct a `ui::Form`, assign `content`, install `onAction` for commands and `onChange` for user edits, then call `ui::run`. Use the callback's `FormView&` to read or update mounted controls. Keep the data and captures used by callbacks alive for the lifetime of the form.
- Virtual cell callbacks may be called repeatedly during painting or navigation. Supply an immutable snapshot for structural updates. For a single record backed by live UI-thread data, change its values and call `refreshTableRow` with its ID. Programmatic selection changes are silent, so refresh dependent controls in the same action.
- For a Linux or macOS form, nest rows and columns of labels, buttons, icon toolbars, text fields, multiline fields, sliders, numeric fields, drop-down lists and asset tile views. Use `colorPicker(id, caption, rgb)` for a 24-bit accent. Read `colorValue(id)` in `onChange` and load saved colors silently with `setColorValue`. On X11 and AppKit the inline picker commits each changed RGB value as you move a slider or complete a hex entry. Use `comboBox(id, options, index)` for fixed choices. In `onChange`, read `selectedIndex(id)`. `setSelectedIndex` updates the choice silently, and an invalid index clears it. Use `sliderValue` and the silent `setSliderValue` to synchronize an integer thumb with a numeric draft. See [XnSettings](examples/settings.cpp) for fractional input and Apply. Use `tabs` for pages, `groupBox` for titled sections and `scrollArea` inside each tab for smaller windows. Keep Apply and Cancel in a row outside the scroll area. See [Settings](examples/settings.cpp). Set `grow = true` on each child that should share spare space along its parent’s axis. See the [nested form](examples/nested_form.cpp). Use it with `ui::run` or pass it to `Workspace::addPanel`. A mounted `workspace.form(id)` survives float and redock. Use `setTextSilently` when loading a value into the editor. Use `propertyGrid` with `frame` for aligned rows, `section` for collapsible editors, and `grid` or `flow` for responsive layouts. `Form::menus` belongs to a standalone form. Register dock-panel commands with the workspace. Workspace View menus and surface context menus work on all three platforms. Use `XnTools` to exercise both.

## Author graphical skins

For skin creation or review, start with the same [Cobalt pack](extensions/skins/packs/cobalt/skin.json) on all three platforms. Enable `XN_BUILD_SKINS=ON`, validate the pack with `xn_skin_check` and open it in `XnSkinPreview`. The [authoring guide](extensions/skins/README.md) covers dependencies, supported controls, PNG layout and host integration.

## Verify a change

For a new optional module, [add a footprint probe](docs/authoring-widgets.md#measure-an-extension) and run `ctest --test-dir build -C Release -R extension_footprint -V --no-tests=error` after building. For the shared command catalog, run `command_catalog` without a display and exercise the native `studio_menus` test and, on Windows, `studio_shortcuts_windows`.

Run these commands from the repository root with CMake 3.20+ and a C++17 compiler. On Windows use a Visual Studio installation with Desktop development with C++.

```sh
cmake -S . -B build -DBUILD_TESTING=ON -DXN_BUILD_EXAMPLES=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure --no-tests=error
```

For table work on Windows, run `ctest --test-dir build -C Release -R "widget_model|table_tools|table_session|catalog_windows|gallery_table_windows|gallery_ranges_windows" --output-on-failure --no-tests=error`. These checks cover ID-to-cell lookup, viewport and selection preservation, and actual add/edit/delete commands in the gallery. For Linux and macOS run `ctest --test-dir build -R "desktop_collection_contract|table_tools|table_session|object_inspector_restart|gallery_table_edit|form_dialogs" --output-on-failure --no-tests=error`. On headless Linux run the suite under `xvfb-run -a`. Platform prerequisites and the remaining demos are in the [README](README.md).

For changes to XnWidgets itself, track work in Beads. In a checkout without a Beads workspace, initialize it with `bd init --non-interactive --skip-agents`. Use `bd prime` for context and `bd ready` to see existing work.
