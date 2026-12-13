#include "xn/extensions/tags.hpp"
#include "fold.hpp"
#include <algorithm>
#include <set>
#include <stdexcept>

namespace xn {
namespace {
std::wstring trim(std::wstring_view s) {
    auto first=s.find_first_not_of(L" \t\r\n");
    if (first==s.npos) return {};
    return std::wstring(s.substr(first,s.find_last_not_of(L" \t\r\n")-first+1));
}
}
ui::Id TagEditor::keyOf(const std::wstring& name) const {
    return keys_.at(controls::fold(name));
}
ui::TableRows TagEditor::tagRows(const Tags& values) const {
    ui::TableRows rows;
    std::map<int,std::wstring> cells;
    for (const auto& value:values) {
        int key=keyOf(value);
        rows.ids.push_back(key);
        cells.emplace(key,value);
    }
    rows.cell=[items=std::move(cells)](int id,int){return items.at(id);};
    return rows;
}
TagEditor::TagEditor(Ids ids,Tags committed,Tags suggestions):ids_(ids),hints_(std::move(suggestions)) {
    std::set<int> unique{ids.input,ids.add,ids.tags,ids.remove,ids.suggestions};
    if (unique.size()!=5 || *unique.begin()<=0) throw std::invalid_argument("Invalid tag control IDs");
    for (const auto& tag:committed) add(tag);
    for (const auto& tag:hints_) keys_.emplace(controls::fold(trim(tag)),int(keys_.size())+1);
}
bool TagEditor::add(std::wstring_view draft) {
    const auto old=tags_.size();
    while (!draft.empty()) {
        auto end=draft.find_first_of(L",;\t\r\n");
        auto tag=trim(draft.substr(0,end));
        const auto key=controls::fold(tag);
        if (!key.empty() && std::none_of(tags_.begin(),tags_.end(),
                [&](const auto& t){return controls::fold(t)==key;})) {
            keys_.emplace(key,int(keys_.size())+1);
            tags_.push_back(std::move(tag));
        }
        if (end==draft.npos) break;
        draft.remove_prefix(end+1);
    }
    return old!=tags_.size();
}
bool TagEditor::remove(size_t index) {
    if (index>=tags_.size()) return false;
    tags_.erase(tags_.begin()+index);
    return true;
}
TagEditor::Tags TagEditor::suggest(std::wstring_view draft) const {
    Tags out;
    auto query=controls::fold(trim(draft.substr(draft.find_last_of(L",;\t\r\n")+1)));
    std::set<std::wstring> known;
    for (const auto& tag:tags_) known.insert(controls::fold(tag));
    for (const auto& tag:hints_) {
        auto value=trim(tag),key=controls::fold(value);
        if (!key.empty() && key.find(query)!=key.npos && known.insert(key).second) out.push_back(std::move(value));
    }
    return out;
}
ui::Widget TagEditor::widget(std::wstring addCaption,std::wstring removeCaption,
                             std::wstring current,std::wstring choices) const {
    auto input=ui::multilineField(ids_.input,L"",2048);
    input.minViewportHeight=56;
    input.grow=true;
    auto table=[this](int id,std::wstring title,const Tags& names) {
        int selected=names.empty() ? -1 : 0;
        auto w=ui::tableView(id,ui::TableModel::keyed({{std::move(title),156}},tagRows(names)),selected);
        w.minViewportHeight=110; w.grow=true;
        return w;
    };
    auto lists=ui::row({table(ids_.tags,std::move(current),tags_),table(ids_.suggestions,std::move(choices),suggest(L""))});
    lists.grow=true;
    return ui::column({ui::row({std::move(input),ui::button(ids_.add,std::move(addCaption))}),
        std::move(lists),ui::button(ids_.remove,std::move(removeCaption))});
}
void TagEditor::changed(ui::FormView& view,ui::Id id) const {
    if (id!=ids_.input) return;
    auto matches=suggest(view.text(id));
    view.setTableRows(ids_.suggestions,tagRows(matches));
    if (!matches.empty()) view.setSelectedTableRowId(ids_.suggestions,keyOf(matches.front()));
}
bool TagEditor::action(ui::FormView& view,ui::Id id) {
    bool modified=false;
    if (id==ids_.add) modified=add(view.text(ids_.input));
    else if (id==ids_.suggestions) {
        auto draft=view.text(ids_.input);
        const auto matches=suggest(draft);
        auto row=view.selectedTableRowId(id);
        auto item=std::find_if(matches.begin(),matches.end(),[&](const auto& s){return keyOf(s)==row;});
        if (item==matches.end()) return false;
        draft.resize(draft.find_last_of(L",;\t\r\n")+1);
        modified=add(draft+*item);
    } else if (id==ids_.remove || id==ids_.tags) {
        auto row=view.selectedTableRowId(ids_.tags);
        auto item=std::find_if(tags_.begin(),tags_.end(),[&](const auto& s){return keyOf(s)==row;});
        if (item!=tags_.end()) modified=remove(size_t(item-tags_.begin()));
    }
    if (!modified) return false;
    if (id==ids_.add || id==ids_.suggestions) view.setTextSilently(ids_.input,L"");
    view.setTableRows(ids_.tags,tagRows(tags_));
    if (!tags_.empty() && !view.selectedTableRowId(ids_.tags)) view.setSelectedTableRowId(ids_.tags,keyOf(tags_.front()));
    changed(view,ids_.input);
    if (id!=ids_.tags) view.focus(ids_.input);
    return true;
}
} // namespace xn
