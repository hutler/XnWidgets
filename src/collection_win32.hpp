#pragma once

#include "xn/ui.hpp"
#include "theme_win32.hpp"
#include <commctrl.h>
#include <unordered_map>

namespace xn::ui::win32 {
inline bool isCollection(Type type) { return type == Type::list || type == Type::tree || type == Type::table; }

class Collection {
public:
    ~Collection();
    bool initialize(HWND window, Widget& widget);
    bool setTreeNodes(std::vector<TreeNode> nodes);
    bool setTreeText(Id id, std::wstring text);
    Id selectedTreeId() const;
    bool selectTreeId(Id id);
    std::optional<TreeViewport> treeViewport() const;
    bool setTreeViewport(const TreeViewport& viewport);
    bool setTableRows(TableRows rows);
    bool refreshTableRow(Id id);
    Id selectedTableRowId() const;
    bool selectTableRowId(Id id);
    int selected() const;
    void select(int index);
    LRESULT notify(NMHDR& event);
    bool selectionChanged();
    Id selectionToken() const { return rowToken(selected()); }
    std::function<void()> activated;
    void arrange(double scale);
    void applyColors(const ControlPaint& colors, bool highContrast);
private:
    HWND window_ = nullptr;
    Widget* widget_ = nullptr;
    int count_ = 0, last_ = -1;
    bool selecting_ = false;
    Id clickTarget_ = 0;
    Id rowToken(int row) const;
    int hit(POINT point) const;
    static LRESULT CALLBACK input(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
    std::unordered_map<Id, int> tableIndex_;
    struct TreeItems {
        std::shared_ptr<std::vector<TreeNode>> nodes;
        std::unordered_map<Id, int> byId;
        std::vector<int> roots;
        std::vector<std::vector<int>> children;
        std::vector<HTREEITEM> handles;
        std::vector<const Icon*> icons;
        std::unordered_map<const Icon*, int> iconIndices;
        bool prepare(std::shared_ptr<std::vector<TreeNode>> source, bool requireIds);
        bool insert(HWND window, HTREEITEM parent, const std::vector<int>& indices);
        bool materializeExpanded(HWND window, std::vector<bool> branches);
        int index(Id id) const;
    } tree_;
    bool renameTreeLabels(const std::vector<TreeNode>& rows);
    int scrollAnchor(HTREEITEM first, const TreeItems& next, const std::vector<bool>& visible) const;
    int indexOf(HTREEITEM item) const;
    double columnScale_ = 0;
    bool firstLayout_ = true;
    HIMAGELIST images_ = nullptr;
    int imageSize_ = 0;
    bool sizeImages(const TreeItems& tree, int pixels);
};
}
