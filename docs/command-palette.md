# Add a command palette

The optional `xn_command_palette` target links `xn_commands`. It uses a single-line text field, a keyed table and the owner's modal form. Search has no platform UI dependency. A tool using only the catalog can keep linking `xn_commands` on its own.

![Command palette in a floating Content Browser on Windows](assets/command-palette.png)

## Try XnStudioMenus

In [Studio Menus](../examples/studio_menus.cpp), choose **Tools → Float Content Browser**. Enter `Oak` in **Name prefix** and put the caret after the O. Press **Ctrl+P** (**Command+P** also works on macOS), type `zzz` and press **Esc**. Type `X` in the original field. It should now contain `OXak`.

Clear the prefix and reopen the palette. Search for `текстур` and press **Enter** to create a texture. Try `new asset` and press **↓** to select Texture instead of Material. The text field keeps focus while **↑** and **↓** move the selection. **Enter**, **Run** and double-click all use the same command ID. The demo has English captions and accepts English and Russian search terms together.

## Connect a workspace

Start from the [counter with a command catalog](commands.md#connect-a-new-tool). Link `xn_workspace` and `xn_command_palette`, include `<xn/extensions/command_palette.hpp>` and install the combined shortcut list once before calling `run()`. In the counter, replace the original call to `app.setCommands` with the following code.

```cpp
auto keys = catalog.shortcuts();
keys.push_back({{L'P'}, [&] {
    auto* owner = app.form(panel);
    if (!owner) return;
    xn::commands::PaletteOptions options;
    options.entries = {{add, L"Document", L"increment добавить увеличить документ"}};
    xn::commands::showPalette(*owner, catalog, options);
}});
if (!app.setCommands(std::move(keys))) return 1;
```

Choose the mounted form that owns the input field. The shortcut is configurable. If the launcher also belongs to the catalog, set `options.launcher` to its ID to exclude it from the results. Pass the application's current theme in `options.theme`. Use the options' text fields for localized headings, instructions and buttons. Keep captured objects alive until the workspace closes.

## Search and dispatch

`xn::commands::findCommands(catalog, query, options)` returns a snapshot of enabled commands and calls no actions. Each search reads the current localized captions and state. A blank query keeps registration order. All words must match within one command. Exact titles and title prefixes rank first, followed by matches in titles, aliases and section names. Ties keep registration order. The search folds English and Russian case, treats ё like е and ignores repeated spaces. Aliases supply translations. Sections default to the catalog context and distinguish commands that share a caption.

`showPalette` runs on the UI thread. A change to the query replaces the table rows and selects the first match. If a command becomes disabled before confirmation the palette refreshes. The dialog closes before the catalog checks availability again and invokes the chosen ID. Cancellation, an unavailable command or failure to open returns false. Commands can safely move their owning panel after the modal form closes.

For a custom search field, `Form::onTextNavigate` receives the view, the text field's ID and a direction of −1 for Up or +1 for Down. The callback opts the form's single-line text fields into bare arrow handling. Numeric and multiline controls keep their own keyboard behavior.

## Check the integration

Build with examples and tests enabled, then run `ctest --test-dir build -C Release -R "^(command_palette|studio_menus|studio_shortcuts_windows|extension_footprint)$" --output-on-failure --no-tests=error`. The [model test](../tests/command_palette.cpp) runs without a display. The native tests exercise keyboard navigation in a floating Content Browser. The [footprint probe](../tests/footprint/xn_command_palette.cpp) measures a search call separately from the native dialog.
