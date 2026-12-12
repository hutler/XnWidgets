# Workspace command menus

Link `xn_workspace` and include `<xn/dock.hpp>`. The [Studio Menus example](../examples/studio_menus.cpp) runs the same Content Browser on Windows, Linux/X11 and macOS.

When a command also appears in a toolbar or has a shortcut, the [optional command catalog](commands.md) builds these menu entries and actions from the same definition.

## Register the menu bar

Use positive application command IDs. Reuse an ID wherever the same operation appears. IDs can exceed 65535. A heading contains at least one entry. Use a separator between groups.

```cpp
using Entry = xn::ui::MenuEntry;
enum { material = 76001, removeAsset };
auto create = Entry::submenu(L"New Asset", {Entry::command(material, L"Material")});
xn::ui::MenuItems context{create, Entry::separator(), Entry::command(removeAsset, L"Delete")};
xn::ui::MenuActions actions;
actions.invoke = [&](int id) { document.execute(id); };
actions.state = [&](int id) {
    return xn::ui::MenuState{id != removeAsset || document.hasSelection(), false};
};
workspace.setMenuBar({Entry::submenu(L"File", {create}),
                      Entry::submenu(L"Edit", {Entry::command(removeAsset, L"Delete")})}, actions);
workspace.setViewMenu(L"View", {detailsPanel}, L"Reset Layout");
```

Register panels and menus before `run()`. The built-in View menu follows the application menus and keeps its visibility checks and layout reset. A floating window uses the same commands. To route a global shortcut from a focused editor, register it through `Workspace::setCommands` and check its enabled state before dispatching.

## Add icons to context menus

Pass a shared `ui::Icon` as the last argument to `MenuEntry::command` or `MenuEntry::submenu`. A command created with `catalog.menuItem(id)` already carries the toolbar icon. The [example icons](../examples/toolbar_icons.hpp) have transparent backgrounds and 16, 24, 32 and 48 pixel variants.

```cpp
using Entry = xn::ui::MenuEntry;
using demo::ToolIcon; // include "toolbar_icons.hpp" from examples
auto textures = Entry::submenu(L"New Asset", {
    Entry::command(76002, L"Texture", demo::toolIcon(ToolIcon::texture))
}, demo::toolIcon(ToolIcon::add));
xn::ui::MenuItems popup{textures, Entry::separator(),
    Entry::command(76003, L"Delete Asset", demo::toolIcon(ToolIcon::trash))};
```

For flat menus, set `ui::Command::icon` and reuse that command in `Widget::contextMenu` or `Form::menus`. Try right-clicking the progress bar in [XnGallery](../examples/gallery.cpp). For a painted panel, return `xn::dock::SurfaceAction{title, callback, icon}` from the surface's context menu builder. A missing callback disables that item. Existing two-argument actions still work.

Use square rasters with straight-alpha `0xAARRGGBB` pixels. Supply additional sizes in `icon.variants` for high-density displays. Icons appear beside popup commands and submenu labels, including entries opened from the menu bar. Top-level menu headings remain text. Checkmarks have a separate column. Omitting all icons on a menu level keeps its compact layout.

## Open a contextual menu

```cpp
options.onContext = [&](const xn::ui::TileEvent& e) {
    workspace.showMenu(browserPanel, {e.pointer.screenX, e.pointer.screenY}, context, actions);
};
```

The tile event includes the selected asset IDs. When a command should act on that particular selection, capture `e.ids` **by value** in the popup handlers. Right-click or use Shift+F10 with the tiles focused. The menu key also works on Windows and X11. For Windows form trees and tables, use `widget.onContext = [&](xn::ui::MenuPoint screen) { ... };` and pass that point to the same API.

For a button, query its position during the action. The returned point uses the current host window and monitor scale.

```cpp
if (auto anchor = form.menuAnchor(toolsButton))
    workspace.showMenu(browserPanel, *anchor, tools, actions);
```

Both callbacks run on the UI thread. The state callback supplies enabled and checked at opening. Execution checks enabled again. Keep captured application objects alive through tracking. `showMenu` reports whether tracking started. A selection invokes one command. Escape dismisses the menu without executing a command. Native cascades may close one level per Escape.

Windows paints application menu items with the resolved workspace palette and uses native menu tracking. X11 draws the menu with the workspace palette and uses Right and Left to enter and leave a submenu. AppKit supplies native menus and uses the workspace light or dark appearance for contextual menus. The system controls the macOS global menu bar.

## Run the checks

Build `XnStudioMenus` with examples enabled. With `BUILD_TESTING=ON`, run `ctest --test-dir build -C Release -R "^(command_menu|studio_menus)$" --output-on-failure`. The first test exercises the model without a display. The second runs the demo, opens New Asset, exercises cancellation and selection, and opens Tools after floating Content Browser.
