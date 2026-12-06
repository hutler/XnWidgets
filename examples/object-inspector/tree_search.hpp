#pragma once

#include "xn/ui.hpp"
#include <windows.h>
#include <utility>

namespace inspector {
struct TreeLocation {
    xn::ui::Id selected;
    xn::ui::TreeViewport viewport;
};

struct TreeMatches {
    std::vector<xn::ui::TreeNode> rows;
    xn::ui::TreeViewport viewport;
    xn::ui::Id selected = 0;
};

// Input rows are parent-first. Keep each matching row and its path to the root.
inline TreeMatches findByName(std::vector<xn::ui::TreeNode> rows, const std::wstring& query,
                              xn::ui::Id preferred, bool keepEditedRow = false) {
    TreeMatches result;
    std::vector<bool> included(rows.size()), expanded(rows.size());
    for (size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        const bool matches = FindStringOrdinal(FIND_FROMSTART, row.text.c_str(), static_cast<int>(row.text.size()),
                                               query.c_str(), static_cast<int>(query.size()), TRUE) >= 0;
        included[i] = matches || (keepEditedRow && row.id == preferred);
        if (included[i] && (!result.selected || row.id == preferred)) result.selected = row.id;
    }
    for (size_t i = rows.size(); i-- > 0;) {
        const int parent = rows[i].parent;
        if (included[i] && parent >= 0) included[parent] = expanded[parent] = true;
    }
    std::vector<int> newIndex(rows.size());
    for (size_t i = 0; i < rows.size(); ++i) {
        if (!included[i]) continue;
        auto& row = rows[i];
        newIndex[i] = static_cast<int>(result.rows.size());
        if (row.parent >= 0) row.parent = newIndex[row.parent];
        if (expanded[i]) result.viewport.expandedIds.push_back(row.id);
        result.rows.push_back(std::move(row));
    }
    return result;
}
}
