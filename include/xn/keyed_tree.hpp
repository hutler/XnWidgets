#pragma once

#include "xn/surface.hpp"
#include <map>
#include <set>

namespace xn::ui {
// Keys are opaque application strings, including full GUIDs. Empty parent denotes a root.
struct KeyedTreeItem { std::string id, parent; std::wstring label; };

class KeyedTree {
public:
    using Keys = std::vector<std::string>;
    // Parent-first document order. Invalid snapshots leave the tree untouched.
    bool setItems(std::vector<KeyedTreeItem> items);
    // Rename in place, including during a drag. Request a workspace repaint after an external label change.
    bool setLabel(const std::string& id, std::wstring label);
    Keys selected() const;
    bool select(const Keys& keys);
    bool expand(const std::string& id, bool open);
    std::function<void(const Keys&)> onSelection;
    // The application decides before committing. A rejected or cancelled drop leaves items unchanged.
    // On acceptance, onDrop can update the document and call setItems with its resulting snapshot.
    std::function<bool(const Keys&,const std::string& target)> allowDrop;
    std::function<void(const Keys&,const std::string& target)> onDrop;
    // Keep this object alive at its original address while the panel is registered.
    dock::Surface surface();
private:
    std::vector<KeyedTreeItem> items_;
    std::map<std::string,size_t> indices_;
    std::set<std::string> selected_, expanded_, parents_;
    std::vector<size_t> visible_;
    std::vector<int> depths_;
    std::string anchor_, pressed_, target_;
    int top_ = 0, downX_ = 0, downY_ = 0;
    bool dragging_ = false, collapseOnClick_ = false;
    size_t revision_ = 0;
    void rebuild();
    void cancel();
    void choose(const std::string& id,bool toggle,bool range);
    bool input(const dock::SurfaceInput& e);
    void paint(dock::Canvas& canvas,int w,int h,const Palette& palette);
};
}
