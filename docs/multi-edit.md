# Edit one property across several objects

In **XnObjectInspector**, open **Group...**, check **Camera**, **Key light** and **Set dressing**, then click **Edit group**. The picker uses stable object IDs and includes objects outside the tree filter.

1. Collapse and expand **Identity** or **Display**. This changes only the layout. With a fresh profile, **Layer** is blank because the three layers differ.
2. Choose **Display → Layer → Overlay**. One transaction assigns Overlay to all three objects. Press **Ctrl+Z** once to restore **Default**, **Lighting** and **Environment** respectively. **Ctrl+Y** reapplies Overlay. The shortcuts also work in a detached inspector. macOS also accepts Command.
3. The dash in **Show object** means visibility differs. Press Space to show all three objects. Undo restores their individual flags.
4. Type spaces in **Name** and press **Apply name**. The inspector retains the draft and displays an error. Correct the name and apply it once. While editing a shared name, the other properties are disabled.

**Single** or a different tree row leaves the group and discards any pending draft. The group is temporary. The example saves committed properties, layout and the original single tree selection across launches.

## Define categories and a choice

Link `xn_properties` for one object. Keep one set of field definitions in both modes. The categories describe the order and initial expansion of the sections. Give each section a positive ID distinct from every other ID in the form. Assign every field exactly once. Use `fields.grid()` for a flat layout.

```cpp
#include <xn/properties.hpp>
using namespace xn;
enum { nameId = 1, layerId, identityId, displayId };
std::wstring name = L"Camera", layer = L"Default";
ui::PropertySet fields({
    ui::textProperty(nameId, L"Name", {
        [&]{ return name; }, [&](const std::wstring& s){ name = s; return true; }}),
    ui::choiceProperty(layerId, L"Layer", {
        [&]{ return layer; }, [&](const std::wstring& s){ layer = s; return true; }},
        {L"Default", L"Lighting", L"Environment", L"Overlay"})
});
ui::Form form;
form.content = fields.categories({
    {identityId, L"Identity", {nameId}, false},
    {displayId, L"Display", {layerId}}
});
```

Put the declarations after the include inside the function that owns the form. A choice stores the selected string. Each option must be unique and nonempty. An unknown value clears the selection. Map localized labels to persistent keys in the application if needed. Read and set expansion with `view.checked(identityId)` and `view.setChecked(identityId, true)`. Reloading the fields leaves expansion alone.

For a single object, call `fields.load(view, hasObject)` and forward property changes to `fields.edit(view, id)`. An unknown ID, including a section toggle, returns `std::nullopt`. A nonempty error leaves the editor unchanged.

## Choose a dependency

For just a three-state check box, link `xn_ui` and use `ui::checkBox(id, caption, ui::CheckState::mixed)`. A user gesture resolves mixed to checked, then toggles between checked and unchecked. Programmatic `setCheckState` and `setChecked` calls are silent. Read `checkState(id)` when the distinction matters. The older `checked(id)` returns false for both mixed and unchecked.

For group editing, link `xn_multi_edit` alongside `xn_ui` or `xn_workspace`. The extension supplies `xn_properties` and `xn_history`. Reuse the same field IDs and grid for both modes. Keep one history per document. The application owns the objects, selection UI, validation and atomic write.

```cpp
#include <map>
#include <xn/extensions/multi_edit.hpp>

using namespace xn;
using namespace xn::multi_edit;
constexpr ui::Id visible = 3;
std::map<ui::Id, bool> flags{{40, true}, {70, false}, {100, true}};
History history;
Editor group(history, {
    [&](ui::Id id, ui::Id field) -> std::optional<Value> {
        if (field != visible || !flags.count(id)) return {};
        return flags.at(id);
    },
    [&](ui::Id field, const Changes& batch) {
        if (field != visible) return false;
        auto staged = flags;
        for (const auto& change : batch)
            staged.at(change.object) = std::get<bool>(change.after);
        flags.swap(staged);
        return true;
    },
    {} // Optional validator returns an empty string on success.
});
group.select({40, 70, 100});
auto draft = group.inspect(visible);
```

Put this setup in the function that runs your workspace. Keep the document alive through the last history operation. The following code assumes a mounted `ui::FormView& view` with a check box at `visible`.

```cpp
draft.load(view); // silent, even on a mixed selection

// In onChange for this field, when a group is active
if (view.checkState(visible) != ui::CheckState::mixed) {
    auto result = group.commit(draft, view.checked(visible));
    if (result) {
        draft = group.inspect(visible);
        draft.load(view);
    }
    // On failure display result.message or a diagnostic for result.error.
}
```

## Bind the same form to a group

For the layer example above, supply a source that reads and writes strings at `layerId`. In group mode keep a snapshot per field. The form overload uses the property definition to interpret the list index, text, check state or numeric range. It never calls the single-object reader, writer or validator. Put per-object rules in `Source::validate`.

```cpp
auto layers = group.inspect(layerId);
layers.load(view, fields); // Mixed choices have selectedIndex == -1.

// In the layer's onChange callback
auto result = group.commit(layers, fields, view);
if (!result) {
    view.setText(errorLabel, result.message.empty() ? L"Cannot apply layer." : result.message);
    return; // Keep the draft and its original snapshot.
}
reloadInspector(); // Reinspect every field after a successful change.
```

Here `errorLabel` is a label ID and `reloadInspector` is the application's refresh function. Refresh after changing the selection and after successful undo or redo. Only submit a text draft after the user edits it. The blank mixed placeholder is never a request to clear all names. For a workspace, register `catalog.shortcuts()` through `workspace.setCommands` once and use `catalog.toolbar` for both panels, as in [the inspector](../examples/object-inspector/main.cpp).

## Handle selection and history

- Pass unique positive object IDs to `select`. Invalid input leaves the selection intact. Every successful select invalidates outstanding drafts, even if the same IDs return. Call `select({})` when leaving the group.
- Inspect each field with the ID of its check box, text field or numeric editor. A missing object, missing field or inconsistent type yields `State::unavailable`. Empty and unavailable snapshots disable the control. The overload taking a property set also clears it.
- `State::uniform` supplies a value through `common()`. For `State::mixed`, show a separate hint for blank text or numbers and require an explicit user edit. Pass a `std::wstring`, `bool` or finite `double` matching the reader. Validate numeric bounds in the document.
- Read and validate without side effects. The editor checks every original value and validates changed values before calling the writer once with all selected IDs. A writer returning false must leave the entire document unchanged. Use your engine's transaction or stage edits as in the example. Avoid reentering the editor or history from these callbacks.
- Only a successful change records an undo step. Undo and redo check the original IDs again, even if the selection has changed. A missing object or conflicting value blocks the operation and leaves the history cursor in place. Refresh snapshots after a commit, history operation or selection change.

See [the dockable example](../examples/object-inspector/main.cpp), [the public API](../include/xn/extensions/multi_edit.hpp) and [the headless transaction tests](../tests/multi_edit.cpp). Run `XnObjectInspector --automation-check` to exercise the mounted forms without accessing your saved document.
