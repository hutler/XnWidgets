# Platform foundation in 0.13.1

The Windows backend supports building and testing a dockable desktop tool today. Linux/X11 and macOS support the counter-style form. The portable docking model already handles splits, panel IDs and layout serialization. Hosting that model in native windows is currently implemented on Windows. [Build targets](../CMakeLists.txt) · [Desktop backend contract](../src/desktop_host.hpp)

| Area | Evidence | Coverage limit |
| --- | --- | --- |
| Windows window lifecycle and input | The workspace mounts and reparents live panel controls, routes keyboard and mouse events, and releases pointer capture on cancellation. Tests exercise tab and caption drags, split/float, form lookup and clean close. [Workspace implementation](../src/workspace_win32.cpp) · [Public API test](../tests/workspace_api_win32.cpp) | Cross-window pointer routing and docking still reside in the Win32 host. |
| Windows rendering | The GDI paint buffer clips drawing and blits the invalidated rectangle. Native tests compare pixels during divider drags and window resizing. [Paint buffer](../src/paint_buffer_win32.hpp) · [Windows interaction tests](../tests/dock_monitors_win32.cpp) | These tests detect stale pixels. Frame latency under a heavy scene remains unmeasured. |
| Windows displays and restart | Window frames include monitor identity, scale and work area. Restart tests exercise floating windows, maximized bounds, splits, hidden panels and invalid layouts. [Window placement](../src/workspace_layout_win32.cpp) · [Docking guide](docking.md) | The mixed-DPI test requires two displays with different effective DPI. Physically disconnecting the display that holds the inspector still needs a hardware check. |
| Linux and macOS | CI opens a window and exercises label/button updates and actions through X11/Xft and AppKit. [Linux interaction test](../tests/basic_x11.sh) · [macOS interaction test](../tests/basic_macos.mm) | The shared form backend accepts a single column of labels and buttons. Rich forms and native docking are Windows-only. [Form implementation](../src/ui_desktop.cpp) |

The public custom-surface input contract covers pointer presses, motion, release, cancellation, wheel input and shortcut keys. A custom text editor would also need text input and IME composition events. Native Windows text fields already use the system edit control. The desktop host for Linux and macOS currently exposes an `activate(index)` callback. Hosting dockable tools there also requires pointer capture, monitor coordinates and a way to move panels across windows. [Surface API](../include/xn/surface.hpp) · [Desktop host](../src/desktop_host.hpp)

## Windows lifecycle measurement

An isolated-desktop run created and closed 100 workspaces in one process. Each iteration mounted a text field and a tree, floated the tree panel, docked it on the right, floated it again and docked it as a tab. Each iteration checked that the mounted view and selected node survived the transfers. The following process counts were sampled after workspace destruction.

| Completed cycles | GDI objects | USER objects | Process handles |
| ---: | ---: | ---: | ---: |
| 5 | 47 | 38 | 404 |
| 25 | 47 | 37 | 397 |
| 50 | 47 | 37 | 397 |
| 100 | 47 | 32 | 383 |

In the local Windows suite, 32 tests passed. The mixed-DPI test skipped because both displays reported 144 DPI. To repeat the monitor check on a mixed-scale workstation, run `ctest --test-dir build -C Release -R "^dock_mixed_dpi_windows$" -V`. The [CI matrix](../.github/workflows/build.yml) runs the platform-specific suites on Windows, Ubuntu/Xvfb and macOS.
