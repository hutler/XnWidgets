#pragma once
#include "xn/ui.hpp"
#include <map>

namespace xn {
class TagEditor {
public:
    struct Ids { ui::Id input, add, tags, remove, suggestions; };
    using Tags=std::vector<std::wstring>;
    TagEditor(Ids ids,Tags committed={},Tags suggestions={});
    const Tags& values() const { return tags_; }
    // Comma, semicolon, tab and newline are separators. Input alone is a draft.
    bool add(std::wstring_view draft);
    bool remove(size_t index);
    Tags suggest(std::wstring_view draft) const;
    ui::Widget widget(std::wstring add=L"Add",std::wstring remove=L"Remove",
                      std::wstring current=L"Tags",std::wstring choices=L"Suggestions") const;
    void changed(ui::FormView& view,ui::Id id) const;
    bool action(ui::FormView& view,ui::Id id);
private:
    Ids ids_;
    Tags tags_,hints_;
    std::map<std::wstring,ui::Id> keys_;
    ui::TableRows tagRows(const Tags&) const;
    ui::Id keyOf(const std::wstring& name) const;
};
} // namespace xn
