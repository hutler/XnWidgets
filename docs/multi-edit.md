# Edit one property across several objects

Open **XnObjectInspector** with its default document. In **Inspector**, choose **Group...**. Leave **Camera** checked, add **Key light** and **Set dressing**, then choose **Edit group**. The dash in **Show object** means the three flags differ. Click it or press Space to turn all three on. **Undo** restores each original flag. **Redo** repeats the edit.

The blank **Name** field and the "names differ" hint describe the selection. Type a shared name and choose **Apply name** to commit once. Until then, visibility is disabled. Choose **Single** or select another tree row to drop the draft. The picker covers the whole document, including objects outside the tree filter. The group is temporary. The example saves committed properties, layout and the original single tree selection across launches.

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
    if (!result) {
        // Report result.error, result.object and any result.message to the user.
    }
    draft = group.inspect(visible);
    draft.load(view);
}
```

## Handle selection and history

- Pass unique positive object IDs to `select`. Invalid input leaves the selection intact. Every successful select invalidates outstanding drafts, even if the same IDs return. Call `select({})` when leaving the group.
- Inspect each field with the ID of its check box, text field or numeric editor. A missing object, missing field or inconsistent type yields `State::unavailable`. Empty and unavailable snapshots disable the control. Hide or clear any disabled fields for which a previous value would be misleading.
- `State::uniform` supplies a value through `common()`. For `State::mixed`, show a separate hint for blank text or numbers and require an explicit user edit. Pass a `std::wstring`, `bool` or finite `double` matching the reader. Validate numeric bounds in the document.
- Read and validate without side effects. The editor checks every original value and validates changed values before calling the writer once with all selected IDs. A writer returning false must leave the entire document unchanged. Use your engine's transaction or stage edits as in the example. Avoid reentering the editor or history from these callbacks.
- Only a successful change records an undo step. Undo and redo check the original IDs again, even if the selection has changed. A missing object or conflicting value blocks the operation and leaves the history cursor in place. Refresh snapshots after a commit, history operation or selection change.

See [the dockable example](../examples/object-inspector/main.cpp), [the public API](../include/xn/extensions/multi_edit.hpp) and [the headless transaction tests](../tests/multi_edit.cpp). Run `XnObjectInspector --automation-check` to exercise the mounted forms without accessing your saved document.
