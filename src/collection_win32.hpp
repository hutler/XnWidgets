#pragma once

#include "xn/ui.hpp"
#include "theme_win32.hpp"
#include "tree_interaction.hpp"
#include "table_range.hpp"
#include <commctrl.h>
#include <atomic>
#include <unordered_map>

namespace xn::ui::win32 {
inline bool isCollection(Type type) { return type == Type::list || type == Type::tree || type == Type::table; }

class CollectionPeer : public TreeView {
public:
    virtual ~CollectionPeer() = default;
    virtual bool initialize(HWND window, Widget& widget) = 0;
    virtual bool setTreeNodes(std::vector<TreeNode> nodes) = 0;
    virtual bool setTreeText(Id id, std::wstring text) = 0;
    virtual Id selectedTreeId() const = 0;
    virtual bool selectTreeId(Id id) = 0;
    virtual std::optional<TreeViewport> treeViewport() const = 0;
    virtual bool setTreeViewport(const TreeViewport& viewport) = 0;
    virtual bool setTableRows(TableRows rows) = 0;
    virtual bool refreshTableRow(Id id) = 0;
    virtual Id selectedTableRowId() const = 0;
    virtual bool selectTableRowId(Id id) = 0;
    virtual int selected() const = 0;
    virtual void select(int index) = 0;
    virtual LRESULT notify(NMHDR& event) = 0;
    virtual bool selectionChanged() = 0;
    virtual Id selectionToken() const = 0;
    virtual void arrange(double scale) = 0;
    virtual void applyColors(const ControlPaint& colors, bool highContrast) = 0;
    std::function<void()> activated,changed;
    FormView* owner=nullptr;
    virtual TreeView* treeView()=0;
};
using CollectionFactory = std::unique_ptr<CollectionPeer> (*)();
inline std::atomic<CollectionFactory> collectionFactory{nullptr};

class Collection final : public CollectionPeer {
public:
    bool setNodes(std::vector<TreeNode> nodes) override { return setTreeNodes(std::move(nodes)); }
    TreeView* treeView() override { return interaction_.options ? this : nullptr; }
    std::vector<Id> selectedIds() const override { return interaction_.ids(tree_.byId); }
    bool selectIds(const std::vector<Id>& ids) override;
    bool beginRename(Id id) override;
    ~Collection() override;
    bool initialize(HWND window, Widget& widget) override;
    bool setTreeNodes(std::vector<TreeNode> nodes) override;
    bool setTreeText(Id id, std::wstring text) override;
    Id selectedTreeId() const override;
    bool selectTreeId(Id id) override;
    std::optional<TreeViewport> treeViewport() const override;
    bool setTreeViewport(const TreeViewport& viewport) override;
    bool setTableRows(TableRows rows) override;
    bool refreshTableRow(Id id) override;
    Id selectedTableRowId() const override;
    bool selectTableRowId(Id id) override;
    int selected() const override;
    void select(int index) override;
    LRESULT notify(NMHDR& event) override;
    bool selectionChanged() override;
    Id selectionToken() const override { return rowToken(selected()); }
    void arrange(double scale) override;
    void applyColors(const ControlPaint& colors, bool highContrast) override;
private:
    detail::TreeInteraction interaction_;
    detail::TableSelection cells_;
    bool tableInput(UINT msg,WPARAM wp,LPARAM lp);
    void selectCell(int row,int col,bool extend);
    void drawTableRow(NMLVCUSTOMDRAW& draw) const;
    std::vector<Id> visibleIds() const;
    void syncPrimary(bool notify);
    bool revealParents(int row);
    void selectRow(int row);
    void cancelPress();
    bool treeInput(UINT msg,WPARAM wp,LPARAM lp);
    detail::TableEditor edit_;
    HWND field_=nullptr, note_=nullptr;
    bool composing_=false;
    bool openCell(int row,int column);
    bool releasing_=false;
    bool createEditor();
    void placeEditor(RECT r,RECT area,int width);
    void positionCell(bool reveal);
    void endCell(bool restore);
    void commitCell(int step);
    static LRESULT CALLBACK cellProc(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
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
