#include "xn/extensions/pickers.hpp"
#include <algorithm>
#include <stdexcept>
#include "fold.hpp"

namespace xn {
Picker::Picker(Mode mode,ui::TileItems items,PickerLabels labels)
    : mode_(mode),items_(std::move(items)),labels_(std::move(labels)) {
    for (const auto& entry:items_.items) {
        if (entry.id<=0 || !indices_.emplace(entry.id,keys_.size()).second)
            throw std::invalid_argument("Picker needs unique positive IDs");
        keys_.push_back(controls::fold(entry.name+L" "+entry.caption));
    }
}
std::vector<ui::Id> Picker::matches(std::wstring_view query) const {
    auto key=controls::fold(query);
    std::vector<ui::Id> result;
    for (size_t i=0;i<keys_.size();++i)
        if (keys_[i].find(key)!=std::wstring::npos) result.push_back(items_.items[i].id);
    return result;
}
ui::TableRows Picker::rows(const std::vector<ui::Id>& ids) const {
    return {ids,[this](ui::Id id,int) { return items_.items.at(indices_.at(id)).name; }};
}
ui::TileItems Picker::tiles(const std::vector<ui::Id>& ids) const {
    ui::TileItems result;
    result.thumbnail=items_.thumbnail;
    for (auto id:ids) result.items.push_back(items_.items.at(indices_.at(id)));
    return result;
}
std::wstring Picker::caption(ui::Id value) const {
    auto it=indices_.find(value);
    return (it==indices_.end() ? labels_.unset : items_.items[it->second].name)+L"  \u25be";
}
ui::Widget Picker::field(ui::Id button,ui::Id value) const {
    return ui::button(button,caption(value));
}
ui::Form Picker::dialog(ui::Id current,std::function<void(ui::Id)> accept) const {
    enum { input=1, reset, results, choose, cancel, clear };
    constexpr SearchField search{input,reset};
    auto ids=std::make_shared<std::vector<ui::Id>>(matches(L""));
    const bool assets=mode_==Mode::assets;
    auto query=search.widget(labels_.reset);
    // Escape in a transient chooser dismisses the entire draft, including a nonempty filter.
    query.children.front().clearOnEscape=false;
    const auto selected=indices_.find(current);
    const int row=selected!=indices_.end() ? int(selected->second) : ids->empty() ? -1 : 0;
    auto list=assets ? ui::tileView(results,tiles(*ids),100) :
        ui::tableView(results,ui::TableModel::keyed({{labels_.heading,320}},rows(*ids)),row);
    if (assets) list.selectedIndex=row;
    auto ok=ui::button(choose,labels_.choose,ui::ButtonRole::accept);
    ok.enabled=!ids->empty();
    ui::Form f;
    f.title=labels_.title;
    f.theme=labels_.theme;
    f.width=assets ? 510 : 368;
    f.height=assets ? 418 : 300;
    f.padding=10;
    f.content=ui::column({std::move(query),std::move(list),
        ui::row({ui::button(clear,labels_.clear),ui::space(),
                 ui::button(cancel,labels_.cancel,ui::ButtonRole::cancel),std::move(ok)})});
    auto select=[assets,ids](ui::FormView& v,int index) {
        if (ids->empty()) return;
        auto id=ids->at(std::clamp(index,0,int(ids->size())-1));
        if (assets) { if (auto* grid=v.tiles(results)) grid->select(id); }
        else v.setSelectedTableRowId(results,id);
    };
    auto selectedId=[assets](ui::FormView& v) {
        if (!assets) return v.selectedTableRowId(results);
        auto* grid=v.tiles(results);
        return grid ? grid->selectedId() : 0;
    };
    f.onChange=[this,search,assets,ids,select](ui::FormView& v,ui::Id id) {
        if (!search.handleChange(v,id)) return;
        auto next=matches(v.text(input));
        if (assets ? (!v.tiles(results) || !v.tiles(results)->setItems(tiles(next))) :
                     !v.setTableRows(results,rows(next))) { v.close(); return; }
        *ids=std::move(next);
        select(v,0);
        v.setEnabled(choose,!ids->empty());
    };
    f.onTextNavigate=[ids,select,selectedId](ui::FormView& v,ui::Id,int delta) {
        auto it=std::find(ids->begin(),ids->end(),selectedId(v));
        select(v,it==ids->end() ? 0 : int(it-ids->begin())+delta);
    };
    f.onAction=[=](ui::FormView& v,ui::Id id) {
        if (search.handleAction(v,id)) return;
        if (id==cancel) { v.closeWithResult(0); return; }
        if (id!=choose && id!=results && id!=clear) return;
        auto value=selectedId(v);
        if (id!=clear && (!value || std::find(ids->begin(),ids->end(),value)==ids->end())) return;
        accept(id==clear ? 0 : value);
        v.closeWithResult(choose);
    };
    return f;
}
std::optional<ui::Id> Picker::show(ui::FormView& owner,ui::Id button,ui::Id current) const {
    std::optional<ui::Id> picked;
    auto form=dialog(current,[&](ui::Id id){picked=id;});
    if (mode_==Mode::list) form.popupAt=owner.menuAnchor(button);
    owner.showDialog(std::move(form));
    return picked;
}
} // namespace xn
