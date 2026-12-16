#pragma once
#include "tile_peer.hpp"
#include "table_editor.hpp"
#include "table_range.hpp"

namespace xn::ui::detail {
inline bool isDesktopCollection(Type t) { return t==Type::list || t==Type::tree || t==Type::table; }

class CollectionPeer : public TreeView {
public:
    TableSelection cellSelection;
    virtual bool ranges() const=0;
    virtual std::optional<std::wstring> copyCells() const=0;
    virtual bool pasteCells(std::wstring_view text)=0;
    TableEditor editor;
    virtual std::wstring cellTip(int x,int y) const=0;
    virtual TileRect cellBounds() const=0;
    virtual bool editCell(Id id,int column)=0;
    virtual bool submitCell(std::wstring text,int step)=0;
    std::function<void()> syncEditor,openEditor;
    virtual ~CollectionPeer() = default;
    virtual bool initialize(const Widget& w) = 0;
    virtual bool setNodes(std::vector<TreeNode> nodes) = 0;
    virtual bool setLabel(Id key,std::wstring text) = 0;
    virtual bool setRows(TableRows rows) = 0;
    virtual bool refreshRow(Id key) = 0;
    virtual bool selectId(Id id) = 0;
    virtual Id selectedId() const = 0;
    virtual int selected() const = 0;
    virtual void select(int row) = 0;
    virtual std::optional<TreeViewport> viewport() const = 0;
    virtual bool restore(const TreeViewport& viewport) = 0;
    virtual void resize(int width,int height,double scale) = 0;
    virtual void scroll(double rows,double columns=0) = 0;
    virtual void press(int x,int y,bool twice=false,bool toggle=false,bool range=false) = 0;
    virtual void move(int y,int x=0) = 0;
    virtual void release(int x=-1,int y=-1) = 0;
    virtual bool cancelPress()=0;
    virtual void key(TileKey key,bool range=false) = 0;
    virtual void paint(const TilePainter&,const Palette&,bool focused,double density=1) const = 0;
    virtual void context(TilePointer point,bool keyboard=false) = 0;
    std::function<void()> changed,activated,invalidate;
    std::function<void(MenuPoint)> onContext;
};

using CollectionFactory = std::shared_ptr<CollectionPeer> (*)();
inline std::atomic<CollectionFactory> collectionFactory{nullptr};
std::shared_ptr<CollectionPeer> mountCollection();
}
