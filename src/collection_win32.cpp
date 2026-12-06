#include "collection_win32.hpp"
#include <algorithm>
#include <cmath>
#include <climits>

namespace xn::ui::win32 {
namespace {
// A 32-bit image list uses premultiplied BGRA. Preserve aspect ratio and leave padding transparent.
HBITMAP treeBitmap(const Icon& image, int side) {
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), side, -side, 1, 32, BI_RGB};
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap) return nullptr;
    auto* out = static_cast<Color*>(bits);
    std::fill_n(out, size_t(side) * side, 0u);
    const int longest = std::max(image.width, image.height);
    const int width = std::max(1, MulDiv(side, image.width, longest));
    const int height = std::max(1, MulDiv(side, image.height, longest));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto sx = size_t(x) * image.width / width, sy = size_t(y) * image.height / height;
            const Color p = image.pixels[sy * image.width + sx];
            const auto alpha = p >> 24;
            auto channel = [&](unsigned shift) { return (((p >> shift & 255) * alpha + 127) / 255) << shift; };
            out[size_t(y + (side - height) / 2) * side + x + (side - width) / 2] =
                (alpha << 24) | channel(16) | channel(8) | channel(0);
        }
    }
    return bitmap;
}
}

Collection::~Collection() {
    if (images_) ImageList_Destroy(images_);
}

void Collection::rememberIcon(const std::shared_ptr<const Icon>& icon) {
    if (!icon || icon->width <= 0 || icon->height <= 0 ||
        size_t(icon->width) * icon->height != icon->pixels.size()) return;
    if (iconIndices_.emplace(icon.get(), static_cast<int>(icons_.size())).second) icons_.push_back(icon.get());
}

bool Collection::sizeImages(int pixels) {
    if (icons_.empty() || imageSize_ == pixels) return true;
    HIMAGELIST next = ImageList_Create(pixels, pixels, ILC_COLOR32, static_cast<int>(icons_.size()), 1);
    if (!next) return false;
    for (const auto* icon : icons_) {
        HBITMAP bitmap = treeBitmap(*icon, pixels);
        const int index = bitmap ? ImageList_Add(next, bitmap, nullptr) : -1;
        if (bitmap) DeleteObject(bitmap);
        if (index < 0) { ImageList_Destroy(next); return false; }
    }
    TreeView_SetImageList(window_, next, TVSIL_NORMAL);
    if (images_) ImageList_Destroy(images_);
    images_ = next;
    imageSize_ = pixels;
    return true;
}

bool Collection::initialize(HWND window, const Widget& w) {
    window_ = window;
    widget_ = &w;
    if (w.type == Type::tree) {
        if (!w.nodes || w.nodes->size() > INT_MAX) return false;
        count_ = static_cast<int>(w.nodes->size());
        children_.resize(count_);
        handles_.resize(count_);
        std::vector<int> roots;
        for (int i = 0; i < count_; ++i) {
            const auto& node = (*w.nodes)[i];
            const int parent = node.parent;
            if (parent < -1 || parent >= i) return false;
            (parent < 0 ? roots : children_[parent]).push_back(i);
            rememberIcon(node.icon);
            rememberIcon(node.expandedIcon);
        }
        if (!addNodes(TVI_ROOT, roots)) return false;
    } else {
        if (w.type == Type::table && (!w.table || w.table->columns.empty() || !w.table->cell ||
                                      w.table->rows < 0 || w.table->columns.size() > INT_MAX)) return false;
        if (w.options.size() > INT_MAX) return false;
        count_ = w.table ? w.table->rows : static_cast<int>(w.options.size());
        ListView_SetExtendedListViewStyle(window_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        const int columns = w.table ? static_cast<int>(w.table->columns.size()) : 1;
        for (int i = 0; i < columns; ++i) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH;
            column.pszText = const_cast<wchar_t*>(w.table ? w.table->columns[i].title.c_str() : L"");
            column.cx = 100;
            if (ListView_InsertColumn(window_, i, &column) < 0) return false;
        }
        if (!ListView_SetItemCountEx(window_, count_, LVSICF_NOSCROLL)) return false;
    }
    select(w.selectedIndex);
    return true;
}

bool Collection::addNodes(HTREEITEM parent, const std::vector<int>& indices) {
    // Inserting before the first avoids quadratic scans of long sibling lists.
    for (auto it = indices.rbegin(); it != indices.rend(); ++it) {
        const int i = *it;
        TVINSERTSTRUCTW node{};
        node.hParent = parent;
        node.hInsertAfter = TVI_FIRST;
        node.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_CHILDREN;
        node.item.pszText = const_cast<wchar_t*>((*widget_->nodes)[i].text.c_str());
        node.item.lParam = i;
        node.item.cChildren = !children_[i].empty();
        if (!icons_.empty()) {
            node.item.mask |= TVIF_IMAGE | TVIF_SELECTEDIMAGE;
            node.item.iImage = node.item.iSelectedImage = I_IMAGECALLBACK;
        }
        handles_[i] = TreeView_InsertItem(window_, &node);
        if (!handles_[i]) return false;
    }
    return true;
}

int Collection::indexOf(HTREEITEM handle) const {
    TVITEMW item{};
    item.mask = TVIF_PARAM;
    item.hItem = handle;
    return handle && TreeView_GetItem(window_, &item) ? static_cast<int>(item.lParam) : -1;
}

int Collection::selected() const {
    return widget_->type == Type::tree ? indexOf(TreeView_GetSelection(window_)) :
        ListView_GetNextItem(window_, -1, LVNI_SELECTED);
}

void Collection::select(int index) {
    if (index < 0 || index >= count_) index = -1;
    selecting_ = true;
    if (widget_->type == Type::tree) {
        if (index >= 0) {
            std::vector<int> parents;
            for (int p = (*widget_->nodes)[index].parent; p >= 0; p = (*widget_->nodes)[p].parent)
                parents.push_back(p);
            for (auto it = parents.rbegin(); it != parents.rend(); ++it) {
                if (!TreeView_GetChild(window_, handles_[*it])) addNodes(handles_[*it], children_[*it]);
                TreeView_Expand(window_, handles_[*it], TVE_EXPAND);
            }
        }
        TreeView_SelectItem(window_, index < 0 ? nullptr : handles_[index]);
    } else {
        ListView_SetItemState(window_, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
        if (index >= 0) {
            ListView_SetItemState(window_, index, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(window_, index, FALSE);
        }
    }
    last_ = selected();
    selecting_ = false;
}

LRESULT Collection::notify(NMHDR& event) {
    if (event.code == TVN_GETDISPINFOW) {
        auto& item = reinterpret_cast<NMTVDISPINFOW&>(event).item;
        const int index = static_cast<int>(item.lParam);
        if (index < 0 || index >= count_) return 0;
        const auto& node = (*widget_->nodes)[index];
        const bool open = (TreeView_GetItemState(window_, item.hItem, TVIS_EXPANDED) & TVIS_EXPANDED) != 0;
        auto entry = iconIndices_.find(open && node.expandedIcon ? node.expandedIcon.get() : node.icon.get());
        const int image = entry == iconIndices_.end() ? I_IMAGENONE : entry->second;
        if (item.mask & TVIF_IMAGE) item.iImage = image;
        if (item.mask & TVIF_SELECTEDIMAGE) item.iSelectedImage = image;
    } else if (event.code == LVN_GETDISPINFOW) {
        auto& item = reinterpret_cast<NMLVDISPINFOW&>(event).item;
        if (!(item.mask & LVIF_TEXT) || !item.pszText || item.cchTextMax <= 0 ||
            item.iItem < 0 || item.iItem >= count_) return 0;
        const auto& table = widget_->table;
        if (table && (item.iSubItem < 0 || static_cast<size_t>(item.iSubItem) >= table->columns.size())) return 0;
        const auto value = table ? table->cell(item.iItem, item.iSubItem) : widget_->options[item.iItem];
        const auto size = std::min(value.size(), static_cast<size_t>(item.cchTextMax - 1));
        std::copy_n(value.data(), size, item.pszText);
        item.pszText[size] = L'\0';
    } else if (event.code == TVN_ITEMEXPANDINGW) {
        auto& info = reinterpret_cast<NMTREEVIEWW&>(event);
        const int index = static_cast<int>(info.itemNew.lParam);
        if (info.action == TVE_EXPAND && index >= 0 && index < count_ &&
            !TreeView_GetChild(window_, info.itemNew.hItem)) addNodes(info.itemNew.hItem, children_[index]);
    } else if (event.code == LVN_ODFINDITEMW) {
        const auto& find = reinterpret_cast<NMLVFINDITEMW&>(event);
        if (!(find.lvfi.flags & (LVFI_STRING | LVFI_PARTIAL)) || !find.lvfi.psz) return -1;
        const int length = lstrlenW(find.lvfi.psz);
        int row = std::clamp(find.iStart, 0, count_);
        for (int visited = 0; visited < count_; ++visited) {
            if (row == count_) {
                if (!(find.lvfi.flags & LVFI_WRAP)) break;
                row = 0;
            }
            const auto value = widget_->table ? widget_->table->cell(row, 0) : widget_->options[row];
            if (value.size() >= static_cast<size_t>(length) &&
                CompareStringOrdinal(value.c_str(), length, find.lvfi.psz, length, TRUE) == CSTR_EQUAL) return row;
            ++row;
        }
        return -1;
    }
    return 0;
}

bool Collection::selectionChanged() {
    const int next = selected();
    if (selecting_ || next == last_) return false;
    last_ = next;
    return true;
}

void Collection::arrange(double scale) {
    if (widget_->type == Type::tree) {
        sizeImages(std::max(1L, std::lround(16 * scale)));
    } else if (widget_->type == Type::list) {
        RECT r{};
        GetClientRect(window_, &r);
        const int target = std::max(1L, r.right);
        if (ListView_GetColumnWidth(window_, 0) != target) ListView_SetColumnWidth(window_, 0, target);
    } else if (widget_->table && columnScale_ != scale) {
        for (size_t i = 0; i < widget_->table->columns.size(); ++i)
            ListView_SetColumnWidth(window_, static_cast<int>(i),
                std::max(1L, std::lround(widget_->table->columns[i].width * scale)));
        columnScale_ = scale;
    }
    if (firstLayout_ && widget_->type != Type::tree) {
        RECT r{};
        GetClientRect(window_, &r);
        if (r.bottom > 0) {
            firstLayout_ = false;
            if (last_ >= 0) ListView_EnsureVisible(window_, last_, FALSE);
        }
    }
}

void Collection::applyColors(const ControlPaint& c, bool highContrast) {
    const auto bg = highContrast ? GetSysColor(COLOR_WINDOW) : native(c.background);
    const auto fg = highContrast ? GetSysColor(COLOR_WINDOWTEXT) : native(c.text);
    if (widget_->type == Type::tree) {
        TreeView_SetBkColor(window_, bg);
        TreeView_SetTextColor(window_, fg);
    } else {
        ListView_SetBkColor(window_, bg);
        ListView_SetTextBkColor(window_, bg);
        ListView_SetTextColor(window_, fg);
    }
}
}
