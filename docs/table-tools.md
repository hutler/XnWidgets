# Copy and paste a rectangular table range

Link `xn_table_tools` with `xn_ui` or `xn_workspace`. Include [xn/extensions/table_tools.hpp](../include/xn/extensions/table_tools.hpp). A regular `tableView` keeps row selection. Only enabled tables handle rectangular selection and clipboard operations. The parser and transaction code live in the optional library.

## Try the Catalog

Open **XnGallery → Коллекции**. In the table under **Документы**, drag from the first document name through the second status. Shift-click or hold Shift and use the arrows to extend the selection. Copy with Ctrl+C and paste with Ctrl+V (Command on macOS). A focused inline editor keeps its normal text shortcuts. Use Enter or Esc to return to the table.

Copy this tab-separated block, including both lines, and paste it into the selected rectangle.

```text
Alpha	Готов
Beta	Ошибка
```

The status line identifies row 2, column 3. Copy the selection again. All four original values must still be present. Replace **Ошибка** with **Черновик** and paste again. Both names and both statuses now change together. The number column is read-only. The demo keeps edits in memory until exit.

## Add the extension to a virtual table

Start with a [keyed table and cell descriptions](input-and-testing.md#edit-a-virtual-table). The [complete example](../examples/gallery.cpp) stores changes in a sparse map keyed by document ID. This example assumes an existing `model` and an application map named `records` with fields `name` and `draft`. Its cell provider reads that same map. Column 0 is read-only, column 1 is text and column 2 is a choice between **Draft** and **Ready**.

```cpp
namespace tools = xn::table_tools;
tools::Options options;
options.validate = [](const tools::Edit& e) -> std::wstring {
    if (e.column == 1 && e.value.empty()) return L"Name required";
    return {};
};
options.commit = [&](const std::vector<tools::Edit>& edits) -> std::optional<tools::Error> {
    auto next = records;
    for (const auto& e : edits) {
        auto record = next.find(e.id);
        if (record == next.end()) return tools::Error{e.row, e.column, L"Missing document"};
        if (e.column == 1) record->second.name = e.value;
        else record->second.draft = e.value == L"Draft";
    }
    records.swap(next);
    return {};
};
options.onPaste = [](xn::ui::FormView& view, xn::ui::Id, const tools::Result& result) {
    view.setText(42, result ? L"Pasted" : result.error->message);
};
tools::enable(model, std::move(options));
auto table = xn::ui::tableView(41, std::move(model), 0);
```

- `Range{top, left, bottom, right}` and errors use **zero-based, inclusive display coordinates**. Add 1 to show positions to a user. `Edit::id` is the stable row ID. `Edit::row` is the display position for this snapshot.
- A single cell anchors the top left of the incoming block. A multi-cell selection requires an exact size match. The inserted block is highlighted on success. A rejected paste preserves the current range. Replacing the row order cancels a drag and collapses the rectangle to the surviving current row and column.
- The extension parses a rectangular block, checks bounds and stable keys, then validates editable types and calls the optional pure validator in row-major order. Numbers must be finite, checkboxes use `0` or `1`, and choices match their listed strings. Missing cell descriptions are read-only. Copy can include read-only columns.
- The first failure returns its destination and reason. Only a fully validated block reaches `commit`, once. The single-cell `TableCells::commit` is never replayed. **The application owns atomic publication.** Stage writes or use a document transaction. Return an error without publishing if the application vetoes the edit. Avoid changing the table or document during validation. Without a batch commit handler the table is copy-only.
- The UI calls `onPaste` for accepted and rejected paste attempts. It repaints after a successful transaction. Use `FormView::setTableRows` for structural updates and supply the same stable IDs. Keep objects captured by callbacks alive while the form is mounted.

## Test a mounted table without a clipboard

Link the test with `xn_testing` and `xn_table_tools`. Include `<xn/extensions/testing.hpp>` and `<xn/extensions/table_tools.hpp>`. Construct the same form as the application, including `table_tools::enable` on its model. Use a `testing::Session` or the session returned by `WorkspaceSession::form(panelId)`. The methods use the mounted table's row mapping, cell descriptions, validators and transaction handler.

In this example `s` is the session and control 41 has the Name and Status columns from the example above. The second row of input contains an unknown status. The destination starts at display row 1 and column 1, so the error is at row 2 and column 2, counting from zero.

```cpp
if (!s.selectTableRange(41, {1, 1, 2, 2})) return 1;
const auto before = s.copyTableTsv(41);
if (!before) return 2;

auto bad = s.pasteTableTsv(41, L"Alpha\tReady\nBeta\tUnknown");
if (!bad || !bad->error || bad->error->row != 2 || bad->error->column != 2) return 3;
if (s.copyTableTsv(41) != before) return 4;

auto good = s.pasteTableTsv(41, L"Alpha\tReady\nBeta\tDraft");
if (!good || good->error) return 5;
if (s.copyTableTsv(41) != L"Alpha\tReady\r\nBeta\tDraft") return 6;
```

- `selectTableRange` focuses a valid range with the current cell at the bottom right. Out-of-bounds or inverted rectangles leave focus and selection intact. `tableRange` reports the current rectangle. Shift+arrow keys extend it through `Session::send` or `WorkspaceSession::send`.
- `copyTableTsv` returns the selected text in memory. `pasteTableTsv` returns an optional `table_tools::Result`. An empty optional means no attempt was made. Check `result->error` to distinguish a rejected attempt from a successful paste. Both attempts deliver the same result to the registered `onPaste` once.
- A missing binding, missing selection, disabled control or active cell editor prevents transfer. A table enabled without a batch commit accepts copy and reports a paste error. The OS clipboard is never read or changed.

The [runnable contract](../tests/table_session.cpp) checks the source records, write counts and selection as well as the TSV. It covers a rejected edit, a successful batch, a transaction veto, reordered rows and a snapshot replaced inside `onPaste`. See [headless build commands](workspace-testing.md#run-the-contract-tests).

## Format and tests

Copy emits Unicode text separated by tabs and CRLF. Input accepts LF, CRLF or CR and an optional final line ending. Fields containing tabs, line endings or quotes are quoted, with embedded quotes doubled. Empty fields are retained. NUL characters, malformed quoting, ragged blocks, more than 1,000,000 cells or more than 16 Mi wide characters are rejected. The X11 clipboard receiver also limits incoming text to 16 MiB.

Use `tools::copy(model, range)` and `tools::paste(model, range, tsv, options)` without a window or clipboard. See [the model tests](../tests/table_tools.cpp). Run `ctest --test-dir build -C Release -R "table_tools|gallery_ranges_windows|gallery_table_windows|gallery_table_edit" --output-on-failure`. Linux needs Xvfb, xdotool and xclip. Windows uses a separate window station for clipboard tests. The AppKit test uses the runner clipboard and skips replacing a populated local clipboard outside GitHub Actions.
