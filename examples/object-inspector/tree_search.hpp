#pragma once

#include "xn/ui.hpp"
#ifdef _WIN32
#include <windows.h>
#else
#include <algorithm>
#include <locale.h>
#include <wctype.h>
#endif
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

inline bool containsName(const std::wstring& text,const std::wstring& query) {
#ifdef _WIN32
    return FindStringOrdinal(FIND_FROMSTART,text.data(),int(text.size()),query.data(),int(query.size()),TRUE)>=0;
#else
    struct CaseLocale {
        locale_t locale=newlocale(LC_CTYPE_MASK,"en_US.UTF-8",nullptr);
        CaseLocale() { if (!locale) locale=newlocale(LC_CTYPE_MASK,"C.UTF-8",nullptr); }
        ~CaseLocale() { if (locale) freelocale(locale); }
    };
    static const CaseLocale unicode;
    auto fold=[](wchar_t c){ return unicode.locale ? towlower_l(c,unicode.locale) : towlower(c); };
    return query.empty() || std::search(text.begin(),text.end(),query.begin(),query.end(),
        [&](wchar_t a,wchar_t b){return fold(a)==fold(b);})!=text.end();
#endif
}

// Input rows are parent-first. Keep each matching row and its path to the root.
inline TreeMatches findByName(std::vector<xn::ui::TreeNode> rows, const std::wstring& query,
                              xn::ui::Id preferred, bool keepEditedRow = false) {
    TreeMatches result;
    std::vector<bool> included(rows.size()), expanded(rows.size());
    for (size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        const bool matches = containsName(row.text,query);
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
