#include "xn/ui.hpp"
#include <limits>

namespace xn::ui {
TableModel TableModel::keyed(std::vector<TableColumn> columns, TableRows rows) {
    auto ids = std::make_shared<const std::vector<Id>>(std::move(rows.ids));
    const int count = ids->size() <= static_cast<size_t>(std::numeric_limits<int>::max()) ?
        static_cast<int>(ids->size()) : -1;
    TableModel model{std::move(columns), count, {}, ids};
    if (rows.cell) model.cell = [ids, cell = std::move(rows.cell)](int index, int column) {
        return cell(ids->at(index), column);
    };
    return model;
}
}
