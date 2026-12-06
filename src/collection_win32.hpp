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
    bool initialize(HWND window, const Widget& widget);
    int selected() const;
    void select(int index);
    LRESULT notify(NMHDR& event);
    bool selectionChanged();
    void arrange(double scale);
    void applyColors(const ControlPaint& colors, bool highContrast);
private:
    HWND window_ = nullptr;
    const Widget* widget_ = nullptr;
    int count_ = 0, last_ = -1;
    bool selecting_ = false;
    std::vector<std::vector<int>> children_;
    std::vector<HTREEITEM> handles_;
    bool addNodes(HTREEITEM parent, const std::vector<int>& indices);
    int indexOf(HTREEITEM item) const;
    double columnScale_ = 0;
    bool firstLayout_ = true;
    HIMAGELIST images_ = nullptr;
    int imageSize_ = 0;
    std::vector<const Icon*> icons_;
    std::unordered_map<const Icon*, int> iconIndices_;
    void rememberIcon(const std::shared_ptr<const Icon>& icon);
    bool sizeImages(int pixels);
};
}
