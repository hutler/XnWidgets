# Share an action across a menu, toolbar and shortcut

Link `xn_commands` and `xn_workspace` and include [commands.hpp](../include/xn/extensions/commands.hpp). Use `xn_commands` alone for a headless model test. The catalog belongs to the application. Existing forms and workspaces can continue to use their own callbacks.

## Try it in Studio Menus

The [optional command palette](command-palette.md) uses the same actions. Open it with Ctrl+P to find commands by caption, section or translated alias.

Start [XnStudioMenus](../examples/studio_menus.cpp) and choose **File → New Asset → Texture**. Click **Texture** on the toolbar. Choose **Tools → Float Content Browser**, type `Oak` in **Name prefix** and press **Ctrl+T** (also **Command+T** on macOS). The three actions produce `Texture 301`, `Texture 302` and `Oak 303`. Toggle **Large Tiles** and compare the menu checkmark with the toolbar caption.

## Connect a new tool

This complete example increments a counter from three entry points. Clear the checkbox to disable all three.

```cpp
#include <xn/extensions/commands.hpp>

int main() {
    using namespace xn;
    enum { panel = 1, active, status, add = 100 };
    dock::Workspace app(L"Counter");
    bool open = true;
    int count = 0;
    commands::Catalog catalog({
        {{add, L"Add one", {L'K'}},
         [&] { app.form(panel)->setText(status, std::to_wstring(++count)); },
         [&] { return ui::MenuState{open, false}; }, L"document"}
    });
    ui::Form form;
    form.content = ui::column({catalog.toolbar({add}),
        ui::checkBox(active, L"Document open", open), ui::label(L"0", status)});
    form.onAction = [&](ui::FormView&, ui::Id id) { catalog.invoke(id); };
    form.onChange = [&](ui::FormView& view, ui::Id id) {
        if (id == active) {
            open = view.checked(active);
            catalog.refreshToolbar(view, {add});
        }
    };
    if (!app.addPanel({panel, L"Document", std::move(form)}) ||
        !app.setMenuBar({ui::MenuEntry::submenu(L"Edit", {catalog.menuItem(add)})},
                        catalog.menuActions()) ||
        !app.setCommands(catalog.shortcuts())) return 1;
    return app.run();
}
```

- **IDs and scope.** Give each action a unique positive ID. Toolbar IDs also occupy widget IDs in their form. A context such as `document` groups entries for `catalog.list(L"document")`. Use the state callback to decide whether the action applies to the current document or selection. The shortcut is global to the workspace.
- **State and lifetime.** State queries run during toolbar creation, before panels may be mounted, and again during menu tracking and invocation. Keep them free of side effects. An unknown or disabled ID makes `invoke` return false. Menus and shortcuts keep the catalog definitions alive. Keep any application objects captured by reference alive through `run()`.
- **Toolbar updates.** Call `refreshToolbar` after external state or language changes. The text buttons display a checkmark for checked commands. The toolbar owns no local accelerators. Register the returned shortcuts once before `run()`. A disabled global command still reserves its chord.
- **Localization.** The optional second constructor argument maps an ID to a translated caption. Returning an empty string uses the original caption. Build new popup entries with `menuItem` after switching languages. Main menu captions are captured by `setMenuBar` before `run()`. Toolbar tooltips and icons are set when the toolbar is built.
- **Validation.** Registration throws `std::invalid_argument` for invalid IDs, empty fallback captions, missing callbacks, or duplicate IDs and shortcuts. Use a Latin letter or digit with Ctrl or Alt and optional Shift. Case is normalized. An empty shortcut skips registration. Bare letters and Shift-only chords stay available for typing.

## Verify the integration

Run `ctest --test-dir build -C Release -R "^(command_catalog|studio_menus|studio_shortcuts_windows)$" --output-on-failure --no-tests=error`. The [headless test](../tests/commands.cpp) covers a missing document, a stale popup, command conflicts and a language switch. The native tests exercise the demo on Win32, X11 and AppKit.
