#pragma once
#include "xn/ui.hpp"
#include <algorithm>
#include <cmath>
#include <locale>
#include <sstream>

namespace xn::ui::detail {
inline TableCell describeCell(const TableModel& model,int row,int column) {
    if (!model.rowIds || !model.cells || !model.cells->describe || row<0 || row>=model.rows ||
        column<0 || column>=int(model.columns.size())) return {};
    return model.cells->describe((*model.rowIds)[row],column);
}
// The session keeps no reference to a row index or a replaceable snapshot.
struct TableEditor {
    Id id=0;
    int column=0;
    TableCell cell;
    std::wstring value,error;
    std::shared_ptr<const TableCells> callbacks;
    void cancel(){ *this={}; }
    bool begin(const TableModel& m,int row,int col) {
        auto desc=describeCell(m,row,col);
        if (desc.kind==CellKind::readOnly || !m.cells->commit ||
            (desc.kind==CellKind::choice && desc.options.empty())) return false;
        id=m.rowIds->at(row);column=col;cell=std::move(desc);
        callbacks=m.cells;error.clear();
        value=m.cell(row,col);
        return true;
    }
    bool submit(std::wstring draft) {
        if (!id) return false;
        value=std::move(draft);
        error.clear();
        if (cell.kind==CellKind::number) {
            std::wistringstream in(value);
            in.imbue(std::locale::classic());
            double number=0;
            if (!(in>>number) || !std::isfinite(number) || !(in>>std::ws).eof()) error=L"Invalid number";
        }
        if (cell.kind==CellKind::choice && std::find(cell.options.begin(),cell.options.end(),value)==cell.options.end())
            error=L"Select a value";
        if (cell.kind==CellKind::check && value!=L"1" && value!=L"0") error=L"Use 0 or 1";
        if (error.empty()) {
            auto owner=callbacks;
            auto copy=value;
            auto message=owner->commit(id,column,copy);
            if (!id) return true; // Application removed the active row.
            error=std::move(message);
        }
        if (!error.empty()) return false;
        cancel();
        return true;
    }
};
}
