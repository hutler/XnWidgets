#pragma once
#include <xn/table_result.hpp>

namespace xn::table_tools {
struct Edit {
    int row, column;
    ui::Id id; // Stable row ID. Display indices belong to this snapshot only.
    std::wstring value;
};
struct Options {
    // No writes during validation. The transaction callback receives all edits once.
    std::function<std::wstring(const Edit&)> validate;
    // Return an error without publishing changes or commit all edits atomically.
    std::function<std::optional<Error>(const std::vector<Edit>&)> commit;
    std::function<void(ui::FormView&,ui::Id,const Result&)> onPaste;
};

// A single destination cell anchors the block. A larger selection must match it exactly.
std::optional<std::wstring> copy(const ui::TableModel&,Range);
Result paste(const ui::TableModel&,Range,std::wstring_view,const Options&);
// Install before tableView(). Selection belongs to each mounted control.
void enable(ui::TableModel&,Options options = {});
}
