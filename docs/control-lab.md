# Control Lab

Build `XnControlLab` or run it from a release archive. The [example](../examples/control_lab.cpp) docks a native form next to a preview. Both panels can float. The sample uses generated pixels and a simulated task. It does not open files, save changes or run a background service.

![Inspector and image preview on Windows](assets/control-lab.png)

## Choose only the targets you use

The optional libraries use C++17 and existing XnWidgets dependencies. A form needs `xn_ui` or a dock host. The surface controls can also be hosted by an application that implements `dock::Canvas`. Include the header matching the target without the `xn_` prefix, for example `<xn/extensions/pickers.hpp>`.

| Control | Target and header | Try in the demo |
| --- | --- | --- |
| Asset picker | [xn_pickers](../include/xn/extensions/pickers.hpp) | Click **Amber**, type **Ocean** and press Enter. Double-click another tile to select it. |
| Searchable combo | [xn_pickers](../include/xn/extensions/pickers.hpp) | Click **Glass 1**, enter **СТЕКЛО** or **glass**, move with Up/Down and press Enter. Escape cancels. |
| Folder breadcrumbs | [xn_breadcrumbs](../include/xn/extensions/breadcrumbs.hpp) | Narrow the preview and open **...**. Choose a parent with Up/Down and Enter. **Full path** restores the example path. |
| Vector editor | [xn_vector_edit](../include/xn/extensions/vector_edit.hpp) | Turn on **Link axes**, enter 85 and choose **Apply tint**. Undo restores all three axes. The demo rejects all-zero tint. |
| Shortcut editor | [xn_shortcut_edit](../include/xn/extensions/shortcut_edit.hpp) | In **Shortcuts**, record Ctrl+K or Cmd+K. A second press runs the task. Try assigning the Undo shortcut, then press Esc. |
| Tag editor | [xn_tags](../include/xn/extensions/tags.hpp) | Paste **Glass, Metal, Soft** and choose **Add**. Use Enter on a suggestion to add it or on a committed tag to remove it. |
| Numeric scrubber | [xn_scrubber](../include/xn/extensions/scrubber.hpp) | Drag **Opacity** left, hold Shift for fine changes or press Esc to cancel. Release to record one edit. |
| Status bar | [xn_status_bar](../include/xn/extensions/status_bar.hpp) | Start **Run preview** and narrow the panel. The progress meter and primary action take priority. |
| Image viewer | [xn_image_view](../include/xn/extensions/image_view.hpp) | Wheel to zoom, drag to pan, press F to fit, Home for 1:1, A for alpha, I/O to zoom or arrows to pan. |
| Notifications | [xn_toasts](../include/xn/extensions/toasts.hpp) | Choose **Cancel** on the running task, then **Retry**. Hide Preview through View to drop pending notices. |

## Form controls

In an existing application, link the picker target and its host.

```cmake
target_link_libraries(my_tool PRIVATE xn_workspace xn_pickers)
```

Declare the picker, data and current value in a scope that outlives the mounted form. The button ID and the selected object ID belong to separate namespaces.

```cpp
#include <xn/extensions/pickers.hpp>

xn::Picker picker(xn::Picker::Mode::list, {{{17,L"Glass",L""}, {42,L"Metal",L""}},{}});
xn::ui::Id current = 17;
xn::ui::Form form;
form.content = picker.field(1,current);
form.onAction = [&](xn::ui::FormView& view, xn::ui::Id action) {
    if (action != 1) return;
    if (auto result = picker.show(view,1,current)) {
        current = *result;
        view.setText(1,picker.caption(current));
    }
};
```

**Picker.** Use `Mode::assets` with `ui::TileItems::thumbnail` to supply optional cached icons lazily. IDs must be unique and positive. Both modes use a modal form. List mode anchors to the button when the host supplies a desktop location. Results use English and Russian case-insensitive substring matching on name and caption. **Reset filter** restores the list, **Clear** returns zero, and Cancel or Esc returns `std::nullopt`. Supply localized captions and theme with `PickerLabels`. If using `dialog()` directly, keep the picker alive while its rows and callbacks are mounted.

**VectorEdit.** Supply two to four numeric field IDs, a separate link checkbox ID, a range, a reader and an atomic writer. Insert `widget()`, route edits through `changed(view,id)` and call `commit(view,history)` from your Apply action. Rejection reloads the document. Call `load(view)` after an external edit, Undo or Redo. Linking copies the new component to every axis. The reader and writer must target the same record for the life of each undo entry.

**TagEditor.** Supply five form IDs in the order input, add, committed table, remove and suggestion table. Use `widget()`, forward `onChange` to `changed` and forward `onAction` to `action`. A true return from `action` means the committed `values()` changed. Commas, semicolons, tabs and newlines separate names. Editing a draft leaves committed tags alone.

**ShortcutEdit.** Construct the editor from a command catalog and create a `ShortcutEdit::Field` for each editable command. Insert `field.widget(keys)`, call `field.action(keys,id)` for the buttons, and `field.refresh(view,keys)` after changes. Use `WorkspaceEvents::onShortcut` to route keys. This callback runs before fixed workspace commands.

```cpp
events.onShortcut = [&](xn::ui::Shortcut key) {
    const auto result = keys.handle(key);
    if (result == xn::ShortcutEdit::Result::ignored) return false;
    field.refresh(*workspace.form(panel),keys);
    return true;
};
```

Use the editor as the single dispatcher for that catalog. Register independent fixed shortcuts separately. The editor keeps a session copy of assignments. Save `bindings()` yourself if they should persist. Recording consumes supported chords without invoking commands. Escape cancels recording. Ctrl or Alt with A–Z or a digit is supported, including Shift. Command and Option map to Ctrl and Alt on macOS. System-reserved combinations may be intercepted by the OS.

## Surface controls

Give each control its own `dock::Surface`, or translate coordinates and dimensions for a subregion as in the example. Route cancellation and captured mouse events to the control that began the gesture, even outside its rectangle. Use Tab to move among preview regions in the demo.

```cpp
#include <xn/extensions/image_view.hpp>

xn::ImageView image;
xn::dock::Surface surface;
surface.paint = [&](auto& canvas,int w,int h,const auto& palette) {
    image.paint(canvas,w,h,palette);
};
surface.onInput = [&](const auto& event) { return image.input(event); };
```

- **ImageView** takes a shared immutable `ui::IconRaster` with row-major straight-alpha ARGB pixels. Call `setImage(nullptr)` when hiding a retained panel to free its reference. No file decoder is linked. The native canvases implement `pixelScale` and `blit`. A custom canvas can provide both for fast device-pixel rendering or rely on the logical-pixel fallback.
- **Breadcrumbs** accepts a root-to-leaf array of positive IDs and names. Replace it with `setPath` when the application navigates. The `navigate` callback receives the chosen folder ID. Left/Right moves focus. Enter opens the overflow menu or activates a folder. Escape closes the menu. Leave room below the strip for the overflow list.
- **Scrubber** previews through `value()` and writes only on release. The step is per logical pixel, Shift scales it by 0.1. Left and Right also commit individual steps. Keep the document alive for the shared history.
- **StatusBar** takes parts in display order. Higher priority wins when space is tight. Use `update(id,text,percent)` and repaint the surface. This leaves the form tree intact. Left/Right and Enter operate visible actions. The optional Win32 workspace footer can be localized separately with `WorkspaceCaptions::dockHint`.
- **Toasts** draws up to three notices on the existing surface. Call `tick(workspace.isPanelVisible(panel))` on UI ticks and request a repaint when it returns true. Forward input before underlying controls when an overlay is visible. Enter runs the latest action and Esc dismisses it. Actions are removed before invocation, so a callback can safely enqueue a retry. The demo cancels a simulated task when Preview is hidden.

## Verify

```sh
cmake -S . -B build -DBUILD_TESTING=ON -DXN_BUILD_EXAMPLES=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release -R "control_models|control_lab|control_pickers_windows|extension_footprint" --output-on-failure --no-tests=error
```

On headless Linux prefix the last command with `xvfb-run -a`. Run `XnControlLab --check` to mount the native forms and verify stable IDs, filtering, linked drafts, validation, history and command routing. [Model tests](../tests/controls.cpp) run without a display. The [Windows test](../tests/controls_win32.cpp) also drives the actual transient pickers and mouse capture on an isolated desktop.
