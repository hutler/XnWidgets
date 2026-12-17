#include "tree_interaction.hpp"
#include <climits>

namespace xn::ui::detail {

TreeInteraction::Keys TreeInteraction::ids(const Index& index) const {
    Keys result(selected.begin(),selected.end());
    std::sort(result.begin(),result.end(),[&](Id a,Id b){return index.at(a)<index.at(b);});
    return result;
}

void TreeInteraction::cancel() {
    pressed=target=0;
    dragging=narrow_=false;
}

void TreeInteraction::single(Id id) {
    cancel();
    ++revision_;
    selected.clear();
    if (id) selected.insert(id);
    primary=anchor=id;
}

bool TreeInteraction::select(const Keys& keys,const Index& index) {
    if (!options || (!options->multiple && keys.size()>1)) return false;
    std::unordered_set<Id> next;
    for (Id id:keys) if (!index.count(id) || !next.insert(id).second) return false;
    cancel();
    ++revision_;
    selected=std::move(next);
    primary=anchor=keys.empty()?0:keys.back();
    return true;
}

Id TreeInteraction::survivor(const Index& index,Id fallback) const {
    if (index.count(primary)) return primary;
    int best=INT_MAX;
    for (Id id:selected) {
        auto it=index.find(id);
        if (it!=index.end() && it->second<best) { best=it->second; fallback=id; }
    }
    return fallback;
}

void TreeInteraction::reconcile(const Index& index,Id current) {
    cancel();
    ++revision_;
    for (auto it=selected.begin();it!=selected.end();)
        if (!index.count(*it)) it=selected.erase(it); else ++it;
    primary=current;
    if (primary) selected.insert(primary);
    if (!index.count(anchor)) anchor=current;
}

bool TreeInteraction::choose(Id id,bool toggle,bool range,const Keys& visible) {
    const auto old=primary;
    const auto before=selected;
    auto a=std::find(visible.begin(),visible.end(),anchor);
    auto b=std::find(visible.begin(),visible.end(),id);
    if (options->multiple && range && a!=visible.end() && b!=visible.end()) {
        if (!toggle) selected.clear();
        if (b<a) std::swap(a,b);
        selected.insert(a,b+1);
        primary=id;
    } else if (id && toggle && options->multiple) {
        anchor=id;
        if (selected.erase(id)) {
            if (primary==id) primary=selected.empty()?0:*std::min_element(selected.begin(),selected.end());
        } else {
            selected.insert(id);
            primary=id;
        }
    } else {
        selected.clear();
        primary=anchor=id;
        if (id) selected.insert(id);
    }
    if (old==primary && before==selected) return false;
    ++revision_;
    return true;
}

bool TreeInteraction::press(Id id,int x,int y,bool toggle,bool range,const Keys& visible) {
    cancel();
    pressed=id; startX_=x; startY_=y;
    narrow_=!toggle && !range && contains(id);
    return !narrow_ && choose(id,toggle,range,visible);
}

void TreeInteraction::move(Id id,int x,int y,int threshold) {
    if (!pressed || !contains(pressed)) return;
    if (std::abs(x-startX_)+std::abs(y-startY_)>=threshold) dragging=true;
    if (dragging && options->allowDrop && options->onDrop) target=id;
}

TreeInteraction::Release TreeInteraction::release(TreeView& tree,Id id,const std::vector<TreeNode>& rows,const Index& index) {
    const bool click=narrow_ && !dragging && pressed==id;
    const bool drop=dragging && id && options->allowDrop && options->onDrop;
    cancel();
    if (click && choose(id,false,false,{})) return Release::selection;
    if (!drop || !index.count(id)) return Release::unchanged;
    for (int i=index.at(id);i>=0;i=rows[i].parent)
        if (contains(rows[i].id)) return Release::unchanged;
    const auto keys=ids(index);
    const auto revision=revision_;
    if (keys.empty() || !options->allowDrop(keys,id) || revision!=revision_) return Release::unchanged;
    options->onDrop(tree,keys,id);
    return Release::dropped;
}

bool TreeInteraction::beginName(TableEditor& editor,Id id,const std::wstring& label) {
    if (!id || editor.id || !options || !options->rename ||
        (options->canRename && !options->canRename(id))) return false;
    cancel();
    auto callbacks=std::make_shared<TableCells>();
    callbacks->commit=[actions=options](Id key,int,const std::wstring& draft) {
        return actions->rename(key,draft);
    };
    editor.cell.kind=CellKind::text;
    editor.id=id;
    editor.value=label;
    editor.callbacks=std::move(callbacks);
    return true;
}

}
