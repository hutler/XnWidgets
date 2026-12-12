# Search a collection with a clear button

Link the header-only `xn_search_field` target alongside `xn_ui` or `xn_workspace`. The control combines a growing single-line field and a button. It has no list model or search engine. Supply two different positive IDs unique within the form.

```cpp
#include <xn/extensions/search_field.hpp>

xn::SearchField search{4,5};
xn::ui::Form form;
form.content = xn::ui::column({
    xn::ui::label(L"&Search by name"),
    search.widget(L"Clear")
    // Add a tree, table or tile view below the field.
});
form.onChange = [search](xn::ui::FormView& view, xn::ui::Id id) {
    if (!search.handleChange(view,id)) return;
    auto query = view.text(search.input);
    // Filter the collection here. Restore its saved state when query.empty().
};
form.onAction = [search](xn::ui::FormView& view, xn::ui::Id id) {
    if (search.handleAction(view,id)) return;
    // Run unrelated commands here.
};
```

- Pass a localized button caption and an optional initial query to `widget(caption, initial)`. An empty query disables the button. Apply an initial filter when you load the document.
- Call `handleChange` from the form's change handler. It updates the button and returns true for this input. Route the button through `handleAction`. A clear returns focus to the input and sends one change. Keep filtering in the change handler to avoid duplicate work.
- Press Escape in the nonempty field to clear the query. An empty field leaves Escape to the enclosing form. Ordinary text fields keep their existing behavior. To use the same shortcut alone, set `clearOnEscape = true` on a `ui::textField`.
- Restore a previous query with `search.setSilently(view, text)` to update both controls without filtering again. This is useful when the application rejects a collection update.

In [XnObjectInspector](../examples/object-inspector/main.cpp), open a branch, select an object and scroll. Type **prop 27** to reveal matching rows in two branches. Press **Esc** or choose **Clear**. The example restores the previous tree selection, expanded nodes and scroll position using stable IDs.
