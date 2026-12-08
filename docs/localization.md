# Localize a dockable tool

Link `xn_i18n` and include `<xn/extensions/i18n.hpp>`. The application owns the catalog. Each plugin registers its translations with its own key prefix. Keys refer to the meaning of a caption, so a dock tab and its visibility command can share one key.

```cpp
xn::i18n::Catalog tr("en");
std::string error;
if (!tr.add("en", {{"project.open", L"Open {name}"}}, error) ||
    !tr.add("ru", {{"project.open", L"Открыть {name}"}}, error)) return 1;
tr.setLanguage("ru-RU");
auto caption = tr.text("project.open", {{L"name", L"Studio"}});
```

Lookups try the selected tag and its parents, followed by the application's fallback tag and its parents. Tags are ASCII and case insensitive. An unknown key appears verbatim and is reported to `onDiagnostic`. Named parameters can change order. Double literal braces to display them. Missing arguments report the key and show its template. Registering a pack checks templates and matching parameter names before changing existing translations.

## External packs

Enable `XN_BUILD_I18N_JSON=ON` with the nlohmann_json 3.11 CMake package installed. Link `xn_i18n_json` and include `<xn/extensions/i18n_json.hpp>`. Call `xn::i18n::loadJson(tr, "en", path, error)` for a UTF-8 object mapping keys to strings. A failed load preserves the active translations. The embedded catalog target has only a C++17 dependency.

Use `xn_i18n_check examples/notes/ru.json examples/notes/en.json` in CI. The first file supplies the required keys. The validator reports missing translations, duplicate keys and mismatched parameters.

## Change language during editing

Call `setLanguage` on the UI thread, then pass the translated host title, View and reset captions and panel ID/title pairs to `Workspace::setCaptions`. Update the form's labels and buttons through their stable IDs. Translate dynamic messages again using the current model values. Keep user text in the mounted editors. The Notes example applies translated initial values only when creating a new note.

In [Notes](../examples/notes/main.cpp), press **English** or **Русский** below the draft, or use **Ctrl+Shift+L** (**⌘⇧L** on macOS) while typing. The example embeds both JSON files at configure time. The chosen language is saved beside the layout on normal exit.

To check the workflow, select part of a title in floating Details, switch language with the shortcut and type one character. It replaces the selection. Close the tab and choose **View → Details**. The same floating panel returns with its title and caret intact. Windows, AppKit and X11 exercise this scenario in the Notes workflow tests.
