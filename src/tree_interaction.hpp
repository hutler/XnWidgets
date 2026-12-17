#pragma once
#include "table_editor.hpp"
#include <unordered_map>
#include <unordered_set>

namespace xn::ui::detail {

// Shared by native Win32 trees and desktop rows. No native handles survive a snapshot.
struct TreeInteraction {
    using Index=std::unordered_map<Id,int>;
    using Keys=std::vector<Id>;
    std::shared_ptr<const TreeOptions> options;
    Id primary=0, anchor=0, pressed=0, target=0;
    std::unordered_set<Id> selected;
    bool dragging=false;
    bool contains(Id id) const { return selected.count(id)!=0; }
    Keys ids(const Index& index) const;
    bool select(const Keys& keys,const Index& index);
    void single(Id id);
    // Keep surviving keys before falling back to the nearest surviving ancestor.
    Id survivor(const Index& index,Id fallback) const;
    void reconcile(const Index& index,Id current);
    bool choose(Id id,bool toggle,bool range,const Keys& visible);
    bool press(Id id,int x,int y,bool toggle,bool range,const Keys& visible);
    void move(Id id,int x,int y,int threshold);
    // A validated drop is distinct from a click that narrows the selection.
    enum class Release { unchanged, selection, dropped };
    Release release(TreeView& tree,Id id,const std::vector<TreeNode>& rows,const Index& index);
    void cancel();
    bool beginName(TableEditor& editor,Id id,const std::wstring& label);
private:
    int startX_=0,startY_=0;
    bool narrow_=false;
    size_t revision_=0;
};
}
