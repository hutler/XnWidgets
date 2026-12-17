#pragma once
#include "collection_peer.hpp"
#include "tree_interaction.hpp"
#include <unordered_map>

namespace xn::ui::detail {
// The model keeps row indices independent of the visible traversal. Table cells are
// requested only while painting. Programmatic changes never emit a selection event.
class DesktopCollection final : public CollectionPeer {
public:
    std::wstring cellTip(int x,int y) const override;
    TileRect cellBounds() const override;
    bool editCell(Id id,int column) override;
    bool submitCell(std::wstring text,int step) override;
    bool initialize(const Widget& w) override;
    bool ranges() const override { return bool(table_.transfer); }
    std::optional<std::wstring> copyCells() const override { return cellSelection.copy(table_); }
    std::optional<table_tools::Result> pasteRange(std::wstring_view text) {
        if (editor.id) return {};
        auto result=cellSelection.paste(table_,text);
        if (result && *result) redraw();
        return result;
    }
    bool pasteCells(std::wstring_view text) override {
        auto result=pasteRange(text);
        return result && *result;
    }
    bool canSelectRange(TableRange r) const {
        return ranges() && !editor.id && r.top>=0 && r.left>=0 && r.bottom>=r.top &&
               r.right>=r.left && r.bottom<table_.rows && size_t(r.right)<table_.columns.size();
    }
    // Set both endpoints before notifying the form, even when the anchor is on a different row.
    void selectRange(TableRange r) {
        cellSelection.point(r.top,r.left);
        selectCell(r.bottom,r.right,true);
    }
    bool setNodes(std::vector<TreeNode> nodes) override;
    bool setLabel(Id key,std::wstring text) override;
    bool setRows(TableRows rows) override;
    bool refreshRow(Id key) override;
    bool selectId(Id id) override;
    Id selectedId() const override;
    int selected() const override { return selected_; }
    void select(int row) override;
    std::optional<TreeViewport> viewport() const override;
    bool restore(const TreeViewport& viewport) override;
    void resize(int width,int height,double scale) override;
    void scroll(double rows,double columns=0) override;
    std::vector<Id> selectedIds() const override { return interaction_.ids(tree_.index); }
    bool selectIds(const std::vector<Id>& ids) override;
    bool beginRename(Id id) override;
    bool isTree() const { return type_==Type::tree; }
    // ID-based gestures use the same mounted interaction and validation as pointer releases.
    bool beginTreeDrag(Id source) {
        auto& state=interaction_;
        if (editor.id || state.pressed || !state.options || !state.options->allowDrop ||
            !state.options->onDrop || !state.contains(source)) return false;
        // Press the selected row and cross the drag threshold in one logical step.
        state.press(source,0,0,false,false,{});
        state.move(0,1,0,1);
        return state.dragging;
    }
    bool dropTree(Id target) {
        return interaction_.dragging && releaseTree(target)==TreeInteraction::Release::dropped;
    }
    void press(int x,int y,bool twice=false,bool toggle=false,bool range=false) override;
    void move(int y,int x=0) override;
    void release(int x=-1,int y=-1) override;
    bool cancelPress() override;
    void key(TileKey key,bool range=false) override;
    void paint(const TilePainter&,const Palette&,bool focused,double density=1) const override;
    void context(TilePointer point,bool keyboard=false) override;
private:
    TreeInteraction interaction_;
    TreeInteraction::Release releaseTree(Id target) {
        return interaction_.release(*this,target,tree_.nodes,tree_.index);
    }
    void selectionChanged(bool ensureVisible);
    Id hitTree(int x,int y) const;
    std::vector<Id> visibleIds() const;
    struct Tree {
        std::vector<TreeNode> nodes;
        std::vector<std::vector<int>> children;
        std::vector<int> roots,visible,position,depth;
        std::vector<bool> expanded;
        int widthUnits=0; // Half-row units for indentation, icons and text.
        int rowWidth(int i) const;
        std::unordered_map<Id,int> index;
        bool build(std::vector<TreeNode> rows,bool keyed);
        void rebuild();
        void revealParents(int row);
    } tree_;
    Type type_=Type::list;
    TableModel table_;
    std::vector<std::wstring> options_;
    std::unordered_map<Id,int> tableIndex_;
    int selected_=-1, first_=0, horizontal_=0,width_=0,height_=0,line_=22,thumbInset_=-1;
    double scale_=1,wheel_=0;
    int count() const;
    Id clickTarget_=0;
    Id rowToken(int row) const;
    int position(int row) const;
    int rowAt(int position) const;
    int page() const;
    int header() const { return type_==Type::table ? line_ : 0; }
    int extent() const;
    TileRect thumb() const;
    void clampScroll();
    void reveal(int row);
    void userSelect(int row);
    int columnAt(int x) const;
    void selectCell(int row,int col,bool extend);
    void toggle(int row);
    void redraw() { if (invalidate) invalidate(); }
};
}
