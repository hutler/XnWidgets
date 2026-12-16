#pragma once
#include "xn/ui.hpp"
#include <algorithm>
#include <cmath>
#ifdef __APPLE__
#include <locale>
#include <sstream>
#else
#include <charconv>
#endif

namespace xn::ui::detail {
inline TableCell describeCell(const TableModel& model,int row,int column) {
    if (!model.rowIds || !model.cells || !model.cells->describe || row<0 || row>=model.rows ||
        column<0 || column>=int(model.columns.size())) return {};
    return model.cells->describe((*model.rowIds)[row],column);
}
inline std::wstring validateCell(const TableCell& cell,const std::wstring& value) {
    if (cell.kind==CellKind::number) {
        double number=0;
#ifdef __APPLE__
        std::wistringstream in(value);
        in.imbue(std::locale::classic());
        if (!(in>>number) || !(in>>std::ws).eof()) return L"Invalid number";
#else
        // Keep the inline editor's classic-locale decimal and exponent syntax.
        constexpr auto space=L" \t\n\r\v\f";
        auto begin=value.find_first_not_of(space);
        if (begin==value.npos) return L"Invalid number";
        const auto last=value.find_last_not_of(space);
        if (value[begin]==L'+' && (++begin>last || value[begin]==L'-')) return L"Invalid number";
        std::string ascii;
        for (auto i=begin;i<=last;++i) {
            if (static_cast<unsigned>(value[i])>127) return L"Invalid number";
            ascii+=static_cast<char>(value[i]);
        }
        const auto end=ascii.data()+ascii.size();
        const auto parsed=std::from_chars(ascii.data(),end,number);
        if (parsed.ec!=std::errc{} || parsed.ptr!=end) return L"Invalid number";
#endif
        if (!std::isfinite(number)) return L"Invalid number";
    }
    if (cell.kind==CellKind::choice && std::find(cell.options.begin(),cell.options.end(),value)==cell.options.end())
        return L"Select a value";
    if (cell.kind==CellKind::check && value!=L"1" && value!=L"0") return L"Use 0 or 1";
    return {};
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
        error=validateCell(cell,value);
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
