#pragma once
#include "tile_peer.hpp"
#include <unordered_map>

namespace xn::ui::detail {
inline bool isDesktopCollection(Type t) { return t==Type::list || t==Type::tree || t==Type::table; }

// The model keeps row indices independent of the visible traversal. Table cells are
// requested only while painting. Programmatic changes never emit a selection event.
class DesktopCollection {
public:
    bool initialize(const Widget& w);
    bool setNodes(std::vector<TreeNode> nodes);
    bool setLabel(Id key,std::wstring text);
    bool setRows(TableRows rows);
    bool refreshRow(Id key);
    bool selectId(Id id);
    Id selectedId() const;
    int selected() const { return selected_; }
    void select(int row);
    std::optional<TreeViewport> viewport() const;
    bool restore(const TreeViewport& viewport);
    void resize(int width,int height,double scale);
    void scroll(double rows,double columns=0);
    void press(int x,int y,bool twice=false);
    void move(int y);
    void release() { thumbInset_=-1; }
    void key(TileKey key);
    void paint(const TilePainter&,const Palette&,bool focused,double density=1) const;
    void context(TilePointer point,bool keyboard=false);
    std::function<void()> changed,activated,invalidate;
    std::function<void(MenuPoint)> onContext;
private:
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
    void toggle(int row);
    void redraw() { if (invalidate) invalidate(); }
};
}
