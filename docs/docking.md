# Docking in a native application

For a complete two-panel tool with selection and editing across windows, follow [Build a dockable object inspector](build-a-dockable-inspector.md).

Link the CMake target `xn_workspace` and include `<xn/dock.hpp>`. Register each panel with a positive ID, a tab title and either a widget form or a custom-painted surface. Widget IDs are local to each form. This example starts two independent windows.

```cpp
#include "xn/dock.hpp"

int main() {
    xn::dock::Workspace workspace(L"My app");
    xn::ui::Form editor, properties;
    editor.content = xn::ui::column({xn::ui::multilineField(1, L"Draft")});
    properties.content = xn::ui::column({xn::ui::textField(1, L"Untitled")});
    if (!workspace.addPanel({10, L"Editor", std::move(editor)}) ||
        !workspace.addPanel({20, L"Properties", std::move(properties)})) return 1;
    return workspace.run({{10}, {20}});
}
```

`run()` opens all panels as tabs in registration order. For an explicit layout, list each panel exactly once. During a UI callback, `workspace.dockPanel(20, 10, xn::dock::Placement::right)` splits the editor and places Properties on its right. `floatPanel(20)` detaches it. `form(20)` accesses the same live controls after either operation. Use `WorkspaceEvents::onOpened` for the first lookup and `onClosing` to read final values.

On all three platforms a panel can host a single `ui::column` containing labels, buttons, icon toolbars, `textField` and `multilineField`. The same form also works with `ui::run`. To mirror an edit into another panel, read `view.text(id)` in `onChange` and call `setTextSilently` on the destination view. A focused editor carries its selection and insertion point to its new window. In `XnTextInspector`, select part of **Name**, drag the **Inspector** tab outside the window, and type to replace the selection. Drag the tab back and continue typing. [Complete text inspector](../examples/text_inspector.cpp)

To remember a layout, call `workspace.setLayoutFile(path)` before `run()` and keep panel IDs stable across releases. With persistence enabled, closing the first window saves the whole workspace and ends the session. Closing a floating window returns its panels to another host. The next launch restores tab order and selection, split directions and proportions, monitor placement, normal window sizes and maximized state. If a monitor is missing, its windows move onto the primary work area at the current DPI.

On AppKit the monitor key identifies a display and positions use its visible frame and backing scale. On X11 the host uses RandR 1.5 monitor names when available, the window manager’s work area, and the Xft DPI setting. A build or server without RandR uses the X screen bounds. The window manager controls final placement and maximization. Native Wayland sessions use XWayland. [Native restart test](../tests/desktop_layout_restart.cpp)

The path belongs to the application. Notes stores `XnWidgets/Notes/layout.xndock` under the following per-user directory.

| Platform | Directory |
| --- | --- |
| Windows | `%LOCALAPPDATA%` |
| Linux/X11 | An absolute `$XDG_STATE_HOME`, otherwise `~/.local/state` |
| macOS | `~/Library/Application Support` |

The workspace creates the parent directory and replaces the file atomically on save. A failed save makes `run()` return a nonzero result. A missing, invalid or entirely obsolete layout opens the initial windows passed to `run()`. Removed panels are pruned and new panels join the first tab group of the main host.

In Notes, choose **Вид → Сведения** in either window to hide or show the details panel. Try hiding it after docking it on the right and moving the divider. Close the main window, launch Notes again and toggle **Сведения** to restore the previous split. Floating panels also remember their window position. **Вид → Сбросить раскладку** restores the two original windows and keeps the current session’s edits.

In `XnTools` on all three platforms, **Вид → Секвенсер** hides or restores the same timeline. The macOS application menu bar follows the active workspace. On Linux/X11 use the menu bar in either host or press F10, then use the arrow keys and Enter.

To expose these commands in another application, call `workspace.setViewMenu(L"View", {20}, L"Reset layout")` after registering your panels and before `run()`. During the session, `setPanelVisible(id, visible)`, `isPanelVisible(id)` and `resetLayout()` provide the same operations through the API. An inactive tab still counts as visible. A hidden panel keeps its place in the saved layout and its form stays available for in-session updates. Layouts saved by version 0.7.0 are supported.

On Windows, X11 and macOS, each panel listed in the View menu has a **×** at the right of its dock tab. Press and release on the same button to hide the panel. Drag the caption to move it. Closing the active tab selects its next visible neighbor, or its previous neighbor at the end of the strip. The primary host stays open when empty. Reopen the panel from the View menu to restore its position and current contents. Very narrow tabs reserve their remaining space for dragging.

Call `workspace.activatePanel(id)` on the UI thread during a running session to select an open tab in its current group, including in a floating window. It keeps focus in a separate tree or search field. Use `workspace.activatePanel(id, xn::dock::FocusPolicy::restore)` for a deliberate jump to the last usable control or the first available tab stop. This also works for an already active tab. The return value reports tab activation. The OS handles the focus request. Hidden and unknown IDs return false. To reopen a hidden tab, call `setPanelVisible(id, true)` first. See the [document tree example](document-tabs.md#switch-from-a-tree).

For a custom reopen command, call `workspace.setPanelClosable(id, true)` after `addPanel()` and before `run()`, then wire the command to `workspace.setPanelVisible(id, true)`. Use `setPanelClosable(id, false)` to omit the close button from a panel listed in the View menu.

To try an independent CMake project, build the [Notes example](../examples/notes/main.cpp) directly from the repository root.

```sh
cmake -S examples/notes -B build-notes
cmake --build build-notes --config Release
```

Run `build-notes/XnNotes` on Linux or macOS, or `build-notes/Release/XnNotes.exe` with Visual Studio. It links `xn_workspace` and `xn_i18n`. Switch language with **English** or **Русский** below the draft, or use **Ctrl+Shift+L** while editing (**⌘⇧L** on macOS). Typing in **Черновик** updates the word count in **Сведения**, including when that panel floats. A restart restores panel placement and visibility. The draft and title are session data. [Notes source](../examples/notes/main.cpp)

To run the Notes integration checks from a full build, use `ctest --test-dir build -C Release -R "^notes_" --output-on-failure --no-tests=error`. The Linux workflow uses a private Xvfb display with Openbox, xrandr, wmctrl, xdotool, xclip, x11-utils and ImageMagick. The macOS workflow uses native AppKit controls. Both use a temporary profile and launch four separate processes to check floating window bounds, hidden panels and a resized split across restarts.

## Docking in Notes on Linux and macOS

Open **Вид → Сбросить раскладку** to get the two Notes windows. Move **Черновик** onto one display and **Сведения** onto the other. Drag the **Сведения** tab over the draft. The receiving pane shows five targets. Hover over the right target and the outline marks the exact right-hand split, including its tab strip. Release to dock there. The other side targets split left, above or below. The center target adds a tab. Press **Esc** while holding the mouse to cancel.

To float the panel again, drag its tab into the center of its own pane or out of the workspace. This also works with a maximized host. The primary window stays open when its last tab leaves. Use the tab to dock a floating panel. The system title bar moves its window under AppKit or the X11 window manager.

AppKit places the guides in the receiving window’s points and draws them at that screen’s backing scale. X11 uses root coordinates and the session’s Xft DPI. Under XWayland the compositor controls the mapping from that coordinate space to physical display pixels. Use two displays in the same desktop space for a cross-monitor drag.

## Drag and drop in the Windows editor demo

To detach **Инспектор** from a combined window, drag its tab into the center of its own pane and release. This also works when the window is maximized. You can also drop the tab outside the workspace or double-click it to detach.

To dock **Инспектор** on the right, drag its tab over **Сцена**. A cross appears in the receiving pane. Point at the right arrow and release when the outline frames the intended area. The other arrows split left, above or below. The center adds a tab. Tab drags also accept the pane edges and tab strip as drop targets.

You can also drag a floating single-panel window by its title bar. Release on a target in the cross to dock, or away from the cross to place the window normally. The floating window becomes translucent during the drag. Press **Esc** to cancel.

On Windows, `ctest --test-dir build -C Release -R dock_mixed_dpi -V` exercises Inspector docking and detaching in both directions. It reads the effective DPI of actual windows on the active monitors and skips when all screens have the same DPI. The test runs on a private desktop and leaves Windows display settings to the user.
