# Drive a tool by stable ID

Link `xn_automation` and include `<xn/extensions/automation.hpp>`. The extension runs synchronously inside the application on its UI or model thread. The application decides which controls and actions to expose. The model path needs no display, JSON, service or network endpoint. Link `xn_workspace` as well when using dock panels.

## Try Object Inspector

Run `XnObjectInspector --automation-check` from the extracted examples. On Windows use the following command to wait for the GUI process and read the result.

```powershell
(Start-Process .\XnObjectInspector.exe -ArgumentList '--automation-check' -Wait -PassThru).ExitCode
```

The check uses fresh in-memory objects and leaves saved properties, selection and layout untouched. It selects light 70, edits its name, detaches Inspector, reads the mounted field again and invokes the document's Undo command. Zero means success. A nonzero step number identifies a failure in the [shared scenario](../examples/object-inspector/automation_scenario.hpp) or the [mounted checks](../examples/object-inspector/main.cpp). Normal startup keeps the interactive workflow.

## Expose a small set of actions

Register the panel before its controls. A key combines a panel ID and a control ID. Use `{panel,0}` for the panel itself and `{0,command}` for a workspace command. Captions describe targets to humans. Code always addresses IDs.

```cpp
#include <xn/extensions/automation.hpp>

void chooseLight(xn::dock::Workspace& workspace, xn::ui::FormView& hierarchy,
                 std::function<void(xn::ui::FormView&)> syncInspector) {
    namespace a = xn::automation;
    a::Session app({
        a::panel(workspace, 1, L"Objects"),
        a::tree(hierarchy, {1,1}, L"Scene", [] {
            return std::vector<xn::ui::Id>{40,70};
        }, syncInspector)
    });
    auto before = app.snapshot();
    auto result = app.perform(before, {1,1}, a::Select{70});
    if (!result) return; // Report result.error and the optional result.message to the caller.
    auto after = app.snapshot();
    const auto* tree = after.find({1,1});
    if (tree && tree->state.object == 70) { /* selection confirmed */ }
}
```

Create bindings after mounting. Destroy the session before the borrowed views, properties, workspace or captured model go away. Keep a snapshot alive while reading its entries.

| Binding | Operation | Contract |
| --- | --- | --- |
| `panel(workspace,id,caption,true)` | `Float{}` | Opt into floating with the final argument. Read `state.floating` to check host ownership. Hidden panels and their children are omitted. Inactive tabs retain workspace visibility. |
| `tree(view,key,caption,nodes,sync)` | `Select{nodeId}` | Return only selectable stable object IDs. After successful silent selection the adapter calls the same selection handler as the UI. |
| `text(view,key,caption,properties,subject)` | `Edit{value}` | Return the selected object's ID or zero to disable editing. A single-line draft goes through the property validator and writer, then refreshes only that editor. The writer owns history. |
| `command(catalog,id,visible)` | `Invoke{}` | Register each command separately. The optional visibility predicate hides a command. Enabled and checked states come from the catalog. Invocation means the handler ran. Read the resulting model to verify its effect. |

For a headless model supply [bindings with pure readers and application writers](../tests/automation.cpp). Omit the writer for read-only access. Return a state with `visible=false` to omit a target. Expose only data intended for callers, including node IDs and validation messages. Leave private controls unregistered. A failed writer must leave the document unchanged.

## Guard against stale state

Take a fresh snapshot after each successful operation. The session checks the snapshot identity and rereads the exposed states before executing an action. Call `app.invalidate()` when replacing the underlying document, reusing IDs or changing command meaning without changing exposed state. Recreate bindings when their borrowed views or captions change. Avoid automatically retrying an edit against a new selection.

`Error::unknown` covers unregistered keys and node IDs outside the exposed set. `forbidden` covers hidden targets, read-only targets and incompatible actions. Other errors distinguish `disabled`, `stale`, `rejected` and reentrant calls (`busy`). Rejected drafts leave both the field and the document intact.

Build with examples and tests enabled, then run `ctest --test-dir build -C Release -R "^automation_" --output-on-failure --no-tests=error`. The `automation_model` test is display-free. The `automation_inspector` test uses actual native panels. On headless Linux prefix the command with `xvfb-run -a`.
