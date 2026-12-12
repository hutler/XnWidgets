# Document commands and unsaved changes

Link `xn_workspace` and include `<xn/dock.hpp>`. Register shortcuts before `run()`. They follow focus across docked and floating panels, including native renderer children. A matching workspace command takes precedence over a control's local keyboard action. Register only the shortcuts the application owns.

```cpp
using namespace xn::dock;
Workspace workspace(L"Editor");
// Add the tool's panels before run().
if (!workspace.setCommands({
    {{L'S'}, [&] { document.save(); }},
    {{L'Z'}, [&] { history.undo(); }},
    {{L'Y'}, [&] { history.redo(); }}
})) return 1;

WorkspaceEvents events;
events.onCloseRequest = [&](CloseRequest request) {
    if (!request.exitsWorkspace || !document.dirty()) return CloseDecision::proceed;
    switch (askSaveDiscardCancel()) {
    case Choice::save:
        return document.save() ? CloseDecision::proceed : CloseDecision::cancel;
    case Choice::discard:
        return CloseDecision::proceed;
    default:
        return CloseDecision::cancel;
    }
};
return workspace.run({}, events);
```

`ui::Shortcut{L'S'}` means Ctrl+S on Windows and Linux. On macOS either Command+S or Control+S matches. Letters and digits are supported. Modifiers must match exactly. Duplicate chords or missing callbacks reject the entire registration and preserve the previous commands.

An application Quit action can call `workspace.requestClose()` while any panel has focus. It returns false when the application cancels. Window close buttons identify their source through `request.source`. A floating window normally returns its panels to another host. To make its close button quit the entire tool, apply the same document prompt there and return `CloseDecision::exitWorkspace` after saving or discarding. Nested close requests during the prompt return false. A successful normal exit invokes `onClosing` once while the controls are still mounted.

If a floating window's `onCloseRequest` handler calls `resetLayout()` or redocks the last panel, returning `proceed` leaves the new layout intact. The workspace checks whether the original window still exists before merging its panels. The [native contract test](../tests/native_viewport.cpp) exercises both paths and reloads the saved layout with different fallback windows to detect invalid files.
