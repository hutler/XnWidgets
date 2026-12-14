# Choose local files and folders

Link `xn_file_dialogs` beside `xn_ui` or `xn_workspace`. The picker uses XnWidgets forms and a virtual table on Windows, Linux/X11 and macOS. No system file chooser, shell command or additional GUI dependency is required. Set `Options::theme` and `Options::labels` to match your application.

```cpp
#include <xn/extensions/file_dialogs.hpp>

void choose(xn::ui::FormView& owner) {
    namespace picker = xn::file_dialogs;
    picker::Options options;
    options.filters = {{L"SVG (*.svg)", {L"svg"}}, {L"All files", {}}};
    if (auto path = picker::openFile(owner, options)) {
        // Load the selected regular file and handle I/O errors here.
        options.directory = path->parent_path();
    }
    options.suggestedName = L"Drawing.svg";
    if (auto selection = picker::saveFile(owner, options)) {
        // Create exclusively unless selection->replaceExisting was confirmed.
        // The application decides how to write selection->path.
    }
}
```

- Call a modal helper from the UI thread, for example in `Form::onAction`. A mounted dock panel can pass its own `FormView&`. Cancel, Escape and window close yield an empty optional.
- `chooseFolder(owner, options)` lists directories only. Select one and confirm, or navigate to a directory and confirm with no selection. Double-click or press Enter on a directory to open it. Use **Up** for the parent or edit the location and choose **Go**.
- The initial directory defaults to the process working directory. The dialog does not change it. Local enumeration is synchronous. Large or network directories can take time. Names on Unix must be representable as UTF-8.
- Filters accept single extensions like `png` or `.PNG`, compared case-insensitively for ASCII. An empty extension list means all files. An invalid extension such as a wildcard throws `std::invalid_argument`. Saving adds the first extension if none was entered. A mismatched name keeps the dialog open.
- For an existing regular file, **Save as** enables **Replace**. Only this second button authorizes replacement of the displayed path. Editing the name, folder, selection or filter clears the pending confirmation. The picker rejects replacement of symbolic links. The caller must handle changes on disk after selection.
- For a headless test, create a `file_dialogs::Dialog(Mode::save, options)` and pass its `form()` to `xn::testing::Session`. Inspect `result()` after the form closes. Mount a single form per dialog instance at a time. The [tests](../tests/file_dialogs.cpp) exercise all three modes without touching user files.

[Vector Studio](../examples/vector_studio.cpp) opens a static SVG with **Ctrl+O** and saves the canvas with **Ctrl+Shift+S**. New files are created exclusively. Confirmed replacements write a sibling file first. The demo keeps the last successful folder for the current session. Apply edits in the SVG text panel before saving the canvas.

Build `XnVectorStudio` and `xn_file_dialogs_test`. Run `ctest --test-dir build -C Release -R "file_dialogs|vector_studio" --no-tests=error --output-on-failure`. The studio check uses a temporary Unicode filename to exercise saving, refusal of an unconfirmed replacement, opening, Undo and a confirmed replacement.
