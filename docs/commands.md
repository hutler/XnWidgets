# Share an action across a menu, toolbar and shortcut

Link `xn_commands` and `xn_workspace` and include [commands.hpp](../include/xn/extensions/commands.hpp). Use `xn_commands` alone for a headless model test. The catalog belongs to the application. Existing forms and workspaces can continue to use their own callbacks.

## Try it in Studio Menus

The [optional command palette](command-palette.md) uses the same actions. Open it with Ctrl+P to find commands by caption, section or translated alias.

Start [XnStudioMenus](../examples/studio_menus.cpp) and choose **File → New Asset → Texture**. Click **Texture** on the toolbar. Choose **Tools → Float Content Browser**, type `Oak` in **Name prefix** and press **Ctrl+T** (also **Command+T** on macOS). The three actions produce `Texture 301`, `Texture 302` and `Oak 303`. Toggle **Large Tiles** and compare the menu checkmark with the toolbar caption.

### Switch documents

Use **File** or the document toolbar at the bottom of the browser. The demo keeps both documents in memory until the application exits. On macOS you can also use Command for the Ctrl shortcuts.

| Action | Expected result |
| --- | --- |
| **Ctrl+1** opens Workshop | Type `Pine` in Name prefix. **Ctrl+T** creates a texture. |
| **Ctrl+2** opens Reference | **File → New Asset → Texture** and the Texture button are disabled. **Ctrl+T** has no effect. The palette omits unavailable actions. |
| **Ctrl+L** toggles Large Tiles | The **Tools** checkmark and button caption agree. Each document remembers its own tile size. |
| **Ctrl+0** closes the current document | The browser clears. Large Tiles loses its checkmark and becomes unavailable, including via **Ctrl+L**. |
| Return to Workshop | The previous prefix, selection, assets and tile size return. **Ctrl+T** uses the next consecutive asset number. |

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
    auto updates = catalog.observe([&] {
        if (auto* view = app.form(panel)) catalog.refreshToolbar(*view, {add});
    });
    form.onChange = [&](ui::FormView& view, ui::Id id) {
        if (id == active) {
            open = view.checked(active);
            catalog.refresh();
        }
    };
    if (!app.addPanel({panel, L"Document", std::move(form)}) ||
        !app.setMenuBar({ui::MenuEntry::submenu(L"Edit", {catalog.menuItem(add)})},
                        catalog.menuActions()) ||
        !app.setCommands(catalog.shortcuts())) return 1;
    return app.run();
}
```

## Change handlers without rebuilding the workspace

Define IDs, captions, icons, contexts and shortcuts when constructing the catalog. Keep one catalog for the lifetime of the workspace. Its copies and the menu, shortcut, palette and automation adapters resolve the current handler by ID. Two patterns cover the common cases.

- For an application command such as **Texture**, read the active document in the action and its state callback. A read-only document can disable the action without removing it.
- For a document-owned command such as **Large Tiles**, use `bind` to replace both callbacks. Call `unbind` when the document closes. Previously mounted buttons and menu items keep their IDs. The next document can reuse the same bindings.

```cpp
// The command ID was declared when constructing catalog.
bool activate(xn::commands::Catalog& catalog, xn::ui::Id toggle,
              std::shared_ptr<bool> documentGrid) {
    if (!documentGrid) return catalog.unbind(toggle);
    return catalog.bind(toggle,
        [documentGrid] { *documentGrid = !*documentGrid; },
        [documentGrid] { return xn::ui::MenuState{true, *documentGrid}; });
}
```

`isBound(id)` reports whether a handler exists. Use `state(id).enabled` for current availability. An unbound command stays in `list()`, disabled and unchecked. Its shortcut remains reserved. Unknown IDs, empty replacement actions and repeated removals return false and leave the catalog unchanged. A replacement with no state callback defaults to enabled and unchecked. An action can unbind itself. The current call finishes safely, then its captures are released unless another application object also owns them.

## Update views

- **IDs and scope.** Give each action a unique positive ID. Toolbar IDs also occupy widget IDs in their form. A context such as `document` groups entries for `catalog.list(L"document")`. Use the state callback to decide whether the action applies to the current document or selection. The shortcut is global to the workspace.
- **State and lifetime.** State queries run during toolbar creation, before panels may be mounted, and again during menu tracking and invocation. Keep them free of side effects. An unknown or disabled ID makes `invoke` return false. Menu and shortcut adapters keep the catalog alive. Unbind before destroying any application data referenced by the handlers. Keep the optional translator alive for the lifetime of the catalog.
- **Notifications.** Keep the token returned by `observe` in scope while the view needs updates. Releasing the last copy disconnects that observer and releases its captures. Successful `invoke`, `bind` and `unbind` trigger an update. Nested commands refresh once when the outermost call returns. Call `refresh()` for external changes such as switching a document outside a command. Run all operations on the UI thread. Observers should read state and update views only.
- **Toolbar updates.** Build with `toolbar`, then call `refreshToolbar` in the observer for each mounted toolbar. Checked commands display a checkmark. Register `shortcuts()` once before `run()`. Menus query state when opened and the catalog checks it again immediately before dispatch.
- **Localization.** The optional second constructor argument maps an ID to a translated caption. Returning an empty string uses the original caption. Build new popup entries with `menuItem` after switching languages. Main menu captions are captured by `setMenuBar` before `run()`. Toolbar tooltips and icons are set when the toolbar is built.
- **Validation.** Registration throws `std::invalid_argument` for invalid IDs, empty fallback captions, missing callbacks, or duplicate IDs and shortcuts. Use a Latin letter or digit with Ctrl or Alt and optional Shift. Case is normalized. An empty shortcut skips registration. Bare letters and Shift-only chords stay available for typing.

## Verify the integration

Run `ctest --test-dir build -C Release -R "^(command_catalog|command_palette|studio_menus|studio_shortcuts_windows)$" --output-on-failure --no-tests=error`. The [headless test](../tests/commands.cpp) covers a missing document, a stale popup, command conflicts, a language switch, replacing and releasing handlers, self-removal and observer lifetime. The native tests exercise the demo on Win32, X11 and AppKit.
