# Document tabs

Include [xn/extensions/document_tabs.hpp](../include/xn/extensions/document_tabs.hpp). Link the controller and the dockable host with `target_link_libraries(my_editor PRIVATE xn_document_tabs xn_workspace)`. For headless decisions, link `xn_document_tabs` alone. The app owns the documents and decides how to save them. [XnDocumentTabs](../examples/document_tabs.cpp) uses native text editors on Windows, Linux/X11 and macOS.

## Try it

1. Edit **Сцена**. Its title now starts with `*`. Drag **Звук** to the first position. **Сцена** stays active.
2. Select part of the text. Click the **×** of **Сцена** and press Escape or choose **Отмена**. Type one character. It replaces the selection without another click.
3. Close again and choose **Сохранить**. Reopen **Сцена** from **Вид**. Edit it again, choose **Не сохранять** on close and reopen to see the last saved text. Saved copies live in memory until the demo exits.
4. Type a draft in **Сцена** and select a few characters. Click **Свет** in the **Документы** tree, then use Up, Down and Up. The document changes on every key press. The draft and its `*` marker remain. Click **Перейти к документу** and type a character to replace just the selection.

## Switch from a tree

Give each tree row the corresponding panel ID. Register the tree in a separate dock group so it stays visible as the document changes. The default focus policy keeps the tree ready for the next arrow key.

```cpp
list.onChange = [&](xn::ui::FormView& view, xn::ui::Id field) {
    if (field == tree) work.activatePanel(view.selectedTreeId(tree));
};
list.onAction = [&](xn::ui::FormView& view, xn::ui::Id action) {
    if (action != go) return;
    auto id = view.selectedTreeId(tree);
    if (!work.isPanelVisible(id) && !work.setPanelVisible(id, true)) return;
    work.activatePanel(id, xn::dock::FocusPolicy::restore);
};
```

A hidden tab stays hidden during navigation. The button explicitly reopens it. Switching tabs keeps the existing form, selection, draft and modified flag. It never calls the document close, save or discard handlers. Two tabs with identical captions work independently.

## Bind documents by ID

Give each document a unique positive panel ID. Two documents can have the same title. Register all pages before `run` and keep the controller, workspace and captured state alive throughout the run.

```cpp
using namespace xn;
using document_tabs::Id;
dock::Workspace work(L"Editor");
document_tabs::Tabs tabs({
    [&](Id id) { return askToClose(*work.form(work.tabGroup(id).active), id); },
    [&](Id id) { return saveDocument(id, work.form(id)->text(1)); },
    [&](Id id) { return work.form(id)->setTextSilently(1, savedText(id)); }
});

std::vector<Id> ids{71, 23, 42};
for (Id id : ids) {
    ui::Form page;
    auto body = ui::multilineField(1, savedText(id));
    body.grow = true;
    page.content = ui::column({std::move(body)});
    page.onChange = [&, id](ui::FormView& view, ui::Id field) {
        if (field == 1) tabs.setModified(id, view.text(1) != savedText(id));
    };
    if (!tabs.add(work, {id, documentName(id), std::move(page)})) return 1;
}
work.setViewMenu(L"View", ids, L"Reset layout");
dock::WorkspaceEvents events;
events.onCloseRequest = [&](dock::CloseRequest request) {
    if (request.exitsWorkspace && !tabs.confirmExit()) return dock::CloseDecision::cancel;
    return dock::CloseDecision::proceed;
};
return work.run({ids}, events);
```

Supply `documentName`, `savedText`, `saveDocument` and `askToClose`. The example above assumes every tab in the group hosts a form. For a group containing painted or native panels, supply your own modal owner. Use the already active form for a background close. The dialog returns `document_tabs::Choice::save`, `discard` or `cancel`. Treat Escape and the dialog's system close button as cancel.

- Call `setModified(id, true)` on a change and `setModified(id, false)` on return to the saved revision. For large documents compare history revisions. `tabs.save(id)` runs the save callback for a dirty document and clears the marker on success.
- A click on **×**, a View toggle and `work.setPanelVisible(id, false)` share the same guard. Clean tabs close immediately. A missing decision, cancellation, a failed save or a failed discard keeps the tab open. Only return success from the discard callback after restoring the editor. Leave the draft untouched on failure.
- Closing hides the page in place. `work.setPanelVisible(id, true)` selects it again. Reset layout restores the original groups and visibility. Hiding a tab retains its editor and application data for reuse.
- Window close is a separate request. A floating window may just return tabs to the main window. On application exit `confirmExit()` asks about every dirty document. Successful saves stand. Discard waits for teardown so a later cancel keeps earlier drafts intact. Nested decisions are rejected.
- For tests without a display use `tabs.add(id, title)` and `tabs.confirmClose(id)`. A mounted document runs that check automatically.

## Order and focus

During `run`, `work.tabGroup(id)` returns the visible IDs in display order and the active ID of that group. A hidden member can also identify the group. An empty group has active ID zero. `work.moveTab(42, 71)` moves 42 into the current visible slot of 71 and shifts intervening tabs. Both endpoints must be visible, reorderable members of the same group. Invalid moves and no-ops return false. Hidden slots stay fixed.

Dragging along the strip previews the new order. Releasing commits it without rebuilding controls. Escape cancels the gesture. Drag outside the strip to use regular [docking](docking.md). For custom panels, opt in before `run` with `Workspace::setTabActions`. Ordinary panels keep their original interaction.

Run `ctest --test-dir build -C Release -R "document_tabs|document_workspace" --output-on-failure` for the decision model, workspace API and platform input scenario. The X11 input test uses Xvfb, xdotool, xwininfo and xclip.
