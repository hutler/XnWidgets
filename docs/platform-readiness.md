# Platform foundation

Windows, Linux/X11 and macOS host dockable native render targets, painted surfaces and text forms. All three expose workspace shortcuts, close decisions and a multi-select tree, and persist workspace layouts. [Build targets](../CMakeLists.txt) · [Workspace API](../include/xn/dock.hpp)

| Area | Evidence | Coverage limit |
| --- | --- | --- |
| Windows window lifecycle and input | The workspace mounts and reparents live panel controls, routes keyboard and mouse events, and releases pointer capture on cancellation. Tests exercise tab and caption drags, split/float, form lookup and clean close. [Workspace implementation](../src/workspace_win32.cpp) · [Public API test](../tests/workspace_api_win32.cpp) | Cross-window pointer routing and docking still reside in the Win32 host. |
| Windows rendering | The GDI paint buffer clips drawing and blits the invalidated rectangle. Native tests compare pixels during divider drags and window resizing. [Paint buffer](../src/paint_buffer_win32.hpp) · [Windows interaction tests](../tests/dock_monitors_win32.cpp) | These tests detect stale pixels. Frame latency under a heavy scene remains unmeasured. |
| Windows displays and restart | Window frames include monitor identity, scale and work area. Restart tests exercise floating windows, maximized bounds, splits, hidden panels and invalid layouts. [Window placement](../src/workspace_layout_win32.cpp) · [Docking guide](docking.md) | The mixed-DPI test requires two displays with different effective DPI. Physically disconnecting the display that holds the inspector still needs a hardware check. |
| Linux and macOS dock guides | The Notes workflows hover over an explicit side target, check its rendered highlight and compare the preview with the mounted form after dropping. They also exercise cancellation and resizing the receiver. [X11](../tests/notes_x11.sh) · [AppKit](../tests/notes_macos.mm) | CI uses virtual displays. Physical monitor arrangements and XWayland compositor scaling need separate hardware checks. |
| Linux and macOS | CI mounts native children, floats and redocks an active text editor, and checks clipboard input, caret and selection after transfer. [Native workspace test](../tests/native_viewport.cpp) · [Editable form test](../tests/editable_form.cpp) | Standalone and docked forms support nested rows and columns of labels, buttons, icon toolbars, text fields, sliders, numeric fields and asset tiles. The nested form test resizes two field columns and traverses both rows with Tab and Shift+Tab. XnSettings exercises tab switches, titled groups and scrolling to the last parameter with a 370×200 client. The settings test edits scale by slider and number field, applies a fractional value and verifies both controls in a new process. It also picks a theme from the Appearance drop-down and verifies the selected option and palette after restart. In the custom theme, the same test changes all three RGB channels, checks the accent on a separate control before Apply and reopens the picker in a new process. The full property inspector widget catalog still requires Windows. [Nested form](../examples/nested_form.cpp) [Form implementation](../src/ui_desktop.cpp) |

The public custom-surface input contract covers pointer presses, motion, release, cancellation, wheel input and shortcut keys. A custom text editor would also need text input and IME composition events. Native Windows text fields use the system edit control. Workspace View menus and surface context menus run on all three platforms. The [desktop menu test](../tests/workspace_menus.cpp) exercises node creation, cancellation, visibility and layout reset on AppKit and X11. [Surface API](../include/xn/surface.hpp) · [Workspace backend](../src/workspace_desktop_host.hpp)

## Windows lifecycle measurement

An isolated-desktop run created and closed 100 workspaces in one process. Each iteration mounted a text field and a tree, floated the tree panel, docked it on the right, floated it again and docked it as a tab. Each iteration checked that the mounted view and selected node survived the transfers. The following process counts were sampled after workspace destruction.

| Completed cycles | GDI objects | USER objects | Process handles |
| ---: | ---: | ---: | ---: |
| 5 | 47 | 38 | 404 |
| 25 | 47 | 37 | 397 |
| 50 | 47 | 37 | 397 |
| 100 | 47 | 32 | 383 |

In the local Windows suite, 32 tests passed. The mixed-DPI test skipped because both displays reported 144 DPI. To repeat the monitor check on a mixed-scale workstation, run `ctest --test-dir build -C Release -R "^dock_mixed_dpi_windows$" -V`. The [CI matrix](../.github/workflows/build.yml) runs the platform-specific suites on Windows, Ubuntu/Xvfb and macOS.
