# Build a desktop table tool

This example opens a virtual table of records. Select “Inbox” and press “Insert at top”. The selected record keeps its identity as its row index changes. The full [Gallery application](../examples/gallery.cpp) also edits and deletes records.

## Create the application

In an empty project directory, place the XnWidgets source at `vendor/XnWidgets`. To use the version documented here, run `git clone --branch v0.39.0 --depth 1 https://github.com/hutler/XnWidgets.git vendor/XnWidgets`.

Create `CMakeLists.txt` at the project root.

```cmake
cmake_minimum_required(VERSION 3.20)
project(Records LANGUAGES CXX)
set(XN_BUILD_EXAMPLES OFF)
set(BUILD_TESTING OFF)
add_subdirectory(vendor/XnWidgets)
add_executable(Records main.cpp)
target_link_libraries(Records PRIVATE xn_ui)
```

Create `main.cpp` beside it.

```cpp
#include "xn/ui.hpp"
#include <climits>
#include <string>
#include <utility>
#include <vector>

int main() {
    using namespace xn::ui;
    constexpr Id table = 1, add = 2, selection = 3;
    std::vector<Id> order{40, 70};
    Id lastId = 70;
    auto cell = [](Id id, int column) -> std::wstring {
        if (column == 0) return std::to_wstring(id);
        if (id == 40) return L"Inbox";
        if (id == 70) return L"Archive";
        return L"New record";
    };
    auto model = TableModel::keyed({{L"ID", 80}, {L"Name", 200}}, {order, cell});
    Form form;
    form.title = L"Records";
    form.content = column({tableView(table, std::move(model), 0),
                           label(L"Selected ID 40", selection), button(add, L"Insert at top")});
    form.onChange = [&](FormView& view, Id control) {
        if (control == table)
            view.setText(selection, L"Selected ID " + std::to_wstring(view.selectedTableRowId(table)));
    };
    form.onAction = [&](FormView& view, Id command) {
        if (command != add || lastId == INT_MAX) return;
        auto next = order;
        next.insert(next.begin(), lastId + 1);
        if (view.setTableRows(table, {next, cell})) {
            order = std::move(next);
            ++lastId;
        }
    };
    return run(std::move(form));
}
```

From the project directory, build and run with Visual Studio's x64 generator.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target Records
.\build\Release\Records.exe
```

On Linux or macOS run `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`, `cmake --build build --target Records`, then `./build/Records`.

At startup the selected ID is 40. After one insertion, the IDs read 71, 40, 70 and the label still reads “Selected ID 40”. Selecting “Archive” changes the label to 70.

## Table contract

| Operation | Observable result |
| --- | --- |
| `TableModel::keyed(columns, {ids, cell})` | IDs are unique positive integers in display order. The callback receives the stable ID and zero-based column. Only requested cell text is computed. The initial selection argument of `tableView` is a zero-based index. |
| `view.setTableRows(table, {ids, cell})` | Submit a complete ordered snapshot. Supply a live callback even for an empty table. Changed cell data can use the same IDs. The update keeps the existing columns, selected record, top visible record and horizontal scroll position within native scroll bounds. |
| A selected or top row is removed | Each independently moves to the next surviving row in the previous order, then to the preceding survivor. Selection clears when none survive. |
| `view.selectedTableRowId(table)` | Returns the selected ID, or zero when there is no keyed selection. `selectedIndex` still reports the current position. |
| `view.setSelectedTableRowId(table, id)` | Selects the record and scrolls it into view. Zero clears selection. An unknown ID returns `false`. |
| An update has duplicate or nonpositive IDs, a missing cell callback or an unsupported control | The update returns `false` and retains the previous model. An update or programmatic selection does not call `onChange`. |

The original indexed `TableModel{columns, rowCount, cell}` remains available for read-only virtual data. It requires no per-row IDs. See the [public declarations](../include/xn/ui.hpp) and [native regression tests](../tests/catalog_win32.cpp).
