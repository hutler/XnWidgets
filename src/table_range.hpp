#pragma once
#include "xn/ui.hpp"
#include <algorithm>

namespace xn::ui::detail {
// The optional extension owns the clipboard format and transaction policy.
struct TableTransfer {
    std::function<std::optional<std::wstring>(const TableModel&,TableRange)> copy;
    std::function<std::optional<TableRange>(const TableModel&,TableRange,std::wstring_view,FormView*,Id)> paste;
};

struct TableSelection {
    FormView* owner=nullptr;
    Id control=0;
    int origin=-1, start=0, row=-1, column=0;
    bool dragging=false;
    size_t revision=0;
    void point(int r,int c,bool extend=false) {
        if (!extend || origin<0 || r<0) { origin=r; start=c; }
        row=r; column=c;
        ++revision;
    }
    TableRange range() const {
        if (row<0 || origin<0) return {};
        return {std::min(row,origin),std::min(column,start),std::max(row,origin),std::max(column,start)};
    }
    std::optional<std::wstring> copy(const TableModel& model) const {
        if (!model.transfer || row<0) return {};
        return model.transfer->copy(model,range());
    }
    bool paste(const TableModel& model,std::wstring_view text) {
        if (!model.transfer || row<0) return false;
        // Callbacks can replace the model and selection synchronously.
        const TableModel snapshot=model;
        const auto before=revision;
        auto accepted=snapshot.transfer->paste(snapshot,range(),text,owner,control);
        if (!accepted) return false;
        if (revision==before && origin==row && start==column) {
            origin=accepted->bottom; start=accepted->right;
            ++revision;
        }
        return true;
    }
};
}
