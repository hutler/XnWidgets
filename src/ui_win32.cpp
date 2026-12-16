#include "files_win32.hpp"
#include "xn/ui.hpp"
#include "embedded_win32.hpp"
#include "control_win32.hpp"
#include "divider_win32.hpp"
#include "scroll_win32.hpp"
#include "tabs_win32.hpp"
#include "collection_win32.hpp"
#include "tile_win32.hpp"
#include "actions_win32.hpp"

#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <commctrl.h>
#include <algorithm>
#include <cmath>
#include <deque>
#include <utility>

#include "form_axis.hpp"

namespace xn::ui {
namespace {

struct Item {
    const Widget* widget = nullptr;
    HWND window = nullptr;
    SIZE minimum{};
    int groupTop = 0; // Measured caption and space above the group's content.
    std::vector<Item> children;
    std::unique_ptr<win32::Divider> divider;
    std::unique_ptr<win32::ScrollArea> scroll;
    std::unique_ptr<win32::TabPages> tabs;
    HWND sectionPage = nullptr;
    std::unique_ptr<win32::CollectionPeer> collection;
    win32::Control* control = nullptr;
    double ratio = 0.5;
    std::shared_ptr<const ControlStyle> style;
};

using win32::Control;
constexpr UINT collectionChanged = WM_APP + 121;
int runWindow(Form form, HWND owner);

class Dialog final : public win32::EmbeddedForm {
public:
    explicit Dialog(Form form, bool embedded = false) : form_(std::move(form)), embedded_(embedded) {}
    ~Dialog() override {
        if (embedded_ && window_) DestroyWindow(window_);
        clearBrushes();
        if (font_) DeleteObject(font_);
    }
    std::optional<MenuPoint> menuAnchor(Id id) const override {
        HWND child=control(id);
        RECT rect{};
        if (!child || !IsWindowVisible(child) || !GetWindowRect(child,&rect)) return {};
        return MenuPoint{rect.left,rect.bottom};
    }
    HWND window() const override { return window_; }

    static INT_PTR CALLBACK procedure(HWND window, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK textNavigation(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

private:
    Form form_;
    xn::detail::DropRegistration files_;
    bool embedded_;
    Id silentText_ = 0;
    HWND window_ = nullptr;
    HFONT font_ = nullptr;
    UINT dpi_ = 96;
    Item root_;
    std::vector<Item*> splits_;
    std::vector<Item*> scrollAreas_;
    std::vector<Item*> tabGroups_; // Ancestors precede their nested tab groups.
    std::vector<Item*> sections_, collections_;
    win32::Actions actions_;
    int nextNativeId_ = 16;
    std::deque<Control> controls_; // Native subclasses hold pointers to these entries.
    std::map<Id,std::unique_ptr<win32::TileHost>> tileControls_;
    TileView* tiles(Id id) override {
        auto it=tileControls_.find(id);
        return it==tileControls_.end() ? nullptr : it->second->grid.get();
    }
    win32::Appearance appearance_{};
    std::map<Color, HBRUSH> brushes_;
    COLORREF customColors_[16]{};
    void clearBrushes();
    HBRUSH brush(Color color);
    void refreshTheme();
    bool ready_ = false;

    int px(int logical) const { return static_cast<int>(std::lround(double(logical) * dpi_ * form_.scale / 9600.0)); }
    bool initialize(HWND window);
    bool build(Widget& widget, Item& item, HWND parent, win32::ScrollArea* host = nullptr);
    bool addStepButtons(Control& field);
    void refreshScrollStyle(Item& item);
    bool wheelAt(POINT screen, int delta);
    HWND nativeControl(int nativeId) const;
    void measureContent();
    void refreshMetrics();
    void measure(Item& item, HDC dc, int lineHeight);
    void place(Item& item, int x, int y, int width, int height);
    int heightAt(Item& item, int width);
    int preferredWidth(const Item& item) const;
    int tiles(Item& item, int width, int x, int y, bool arrange);
    void layout();
    SIZE frameSize(int width, int height);
    void resizeAt(POINT origin, SIZE size, bool center);
    HWND control(Id id) const;
    Item* splitItem(Id id) const;
    void updateSplit(Item& item, double ratio);
    std::optional<double> splitRatio(Id id) const override;
    void setSplitRatio(Id id, double ratio) override;

    std::wstring text(Id id) const override;
    bool checked(Id id) const override { return SendMessageW(control(id), BM_GETCHECK, 0, 0) == BST_CHECKED; }
    void setChecked(Id id, bool checked) override;
    CheckState checkState(Id id) const override {
        auto state = SendMessageW(control(id), BM_GETCHECK, 0, 0);
        return state == BST_INDETERMINATE ? CheckState::mixed :
               state == BST_CHECKED ? CheckState::checked : CheckState::unchecked;
    }
    void setCheckState(Id id, CheckState state) override {
        if (state != CheckState::mixed) return setChecked(id,state == CheckState::checked);
        for (const auto& c : controls_)
            if (c.widget->id == id && c.widget->type == Type::checkBox) {
                SendMessageW(c.window, BM_SETCHECK, BST_INDETERMINATE, 0);
                return;
            }
    }
    void expand(Item& item, bool expanded);
    int progressValue(Id id) const override;
    void setProgressValue(Id id, int value) override;
    int showDialog(Form form) override {
        HWND owner = GetAncestor(window_, GA_ROOT);
        HWND previous = GetFocus();
        const int result = runWindow(std::move(form), owner);
        // A workspace can focus its chrome when the modal dialog reactivates the host.
        // Direct focus preserves the edit selection, unlike tab traversal.
        if (previous && GetActiveWindow() == owner && IsChild(owner, previous) &&
            IsWindowVisible(previous) && IsWindowEnabled(previous)) SetFocus(previous);
        return result;
    }
    void closeWithResult(int result) override {
        if (embedded_) PostMessageW(GetParent(window_), WM_CLOSE, 0, 0);
        else EndDialog(window_, result);
    }
    std::optional<int> sliderValue(Id id) const override;
    void setSliderValue(Id id, int value) override;
    std::optional<Color> colorValue(Id id) const override;
    void setColorValue(Id id, Color value) override;
    int selectedIndex(Id id) const override;
    void setSelectedIndex(Id id, int index) override;
    win32::CollectionPeer* collection(Id id, Type type) const;
    TreeView* tree(Id id) override {
        auto* c=collection(id,Type::tree);
        return c ? c->treeView() : nullptr;
    }
    bool setTreeNodes(Id id, std::vector<TreeNode> nodes) override {
        auto* view = collection(id,Type::tree);
        return view && view->setTreeNodes(std::move(nodes));
    }
    Id selectedTreeId(Id id) const override {
        auto* view = collection(id,Type::tree);
        return view ? view->selectedTreeId() : 0;
    }
    bool setSelectedTreeId(Id id, Id node) override {
        auto* view = collection(id,Type::tree);
        return view && view->selectTreeId(node);
    }
    std::optional<TreeViewport> treeViewport(Id id) const override {
        auto* view = collection(id,Type::tree);
        return view ? view->treeViewport() : std::nullopt;
    }
    bool setTreeViewport(Id id, const TreeViewport& viewport) override {
        auto* view = collection(id,Type::tree);
        return view && view->setTreeViewport(viewport);
    }
    bool setTableRows(Id id, TableRows rows) override {
        auto* view = collection(id,Type::table);
        return view && view->setTableRows(std::move(rows));
    }
    Id selectedTableRowId(Id id) const override {
        auto* view = collection(id,Type::table);
        return view ? view->selectedTableRowId() : 0;
    }
    bool setSelectedTableRowId(Id id, Id row) override {
        auto* view = collection(id,Type::table);
        return view && view->selectTableRowId(row);
    }
    bool updateText(Id id, const std::wstring& value, bool silent);
    void setText(Id id, const std::wstring& value) override { updateText(id,value,false); }
    bool setTextSilently(Id id, const std::wstring& value) override { return updateText(id,value,true); }
    bool setTreeText(Id id, Id node, std::wstring value) override {
        auto* view = collection(id,Type::tree);
        return view && view->setTreeText(node,std::move(value));
    }
    bool refreshTableRow(Id id, Id row) override {
        auto* view = collection(id,Type::table);
        return view && view->refreshTableRow(row);
    }
    void setEnabled(Id id, bool enabled) override;
    void focus(Id id) override;
    void setTitle(const std::wstring& title) override { SetWindowTextW(window_, title.c_str()); }
    void setScale(double percent) override;
    void setTopmost(bool enabled) override;
    void setTheme(const Theme& theme) override { form_.theme = theme; refreshTheme(); }
    void setStyle(Id id, std::shared_ptr<const ControlStyle> style) override;
    std::optional<Color> chooseColor(Color initial) override;
    void close() override { closeWithResult(0); }
};

HWND Dialog::control(Id id) const {
    if (auto* split = splitItem(id)) return split->window;
    for (auto* item : scrollAreas_) if (id > 0 && item->widget->id == id) return item->window;
    auto it = std::find_if(controls_.begin(), controls_.end(),
        [id](const Control& c) { return c.widget->id == id && id > 0; });
    return it == controls_.end() ? nullptr : it->window;
}

HWND Dialog::nativeControl(int nativeId) const {
    for (const Control& c : controls_)
        if (GetDlgCtrlID(c.window) == nativeId) return c.window;
    return nullptr;
}

Item* Dialog::splitItem(Id id) const {
    for (auto* item : splits_) if (id > 0 && item->widget->id == id) return item;
    return nullptr;
}

std::optional<double> Dialog::splitRatio(Id id) const {
    if (auto* item = splitItem(id)) return item->ratio;
    return {};
}

void Dialog::setSplitRatio(Id id, double ratio) {
    if (auto* item = splitItem(id)) updateSplit(*item, ratio);
}

void Dialog::updateSplit(Item& item, double ratio) {
    ratio = normalizedRatio(ratio);
    if (item.ratio == ratio) return;
    item.ratio = ratio;
    layout();
    RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    if (form_.onChange && item.widget->id) form_.onChange(*this, item.widget->id);
}

std::wstring Dialog::text(Id id) const {
    for (const Control& c : controls_)
        if (c.widget->type == Type::colorPicker && c.widget->id == id) return c.widget->text;
    HWND item = control(id);
    const int size = GetWindowTextLengthW(item) + 1;
    std::wstring result(size, L'\0');
    result.resize(GetWindowTextW(item, result.data(), size));
    return result;
}

void Dialog::setChecked(Id id, bool checked) {
    for (auto* item : sections_) {
        if (item->widget->id == id) { expand(*item, checked); return; }
    }
    for (const Control& c : controls_) {
        if (c.widget->id == id && (c.widget->type == Type::toggleButton || c.widget->type == Type::checkBox)) {
            SendMessageW(c.window, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
            return;
        }
    }
}

void Dialog::expand(Item& item, bool expanded) {
    if (!expanded && IsChild(item.sectionPage, GetFocus())) SetFocus(item.window);
    SendMessageW(item.window, BM_SETCHECK, expanded, 0);
    ShowWindow(item.sectionPage, expanded ? SW_SHOWNA : SW_HIDE);
    measureContent();
    layout();
}

int Dialog::progressValue(Id id) const {
    for (const Control& c : controls_)
        if (c.widget->type == Type::progress && c.widget->id == id)
            return static_cast<int>(SendMessageW(c.window, PBM_GETPOS, 0, 0));
    return -1;
}

void Dialog::setProgressValue(Id id, int value) {
    for (const Control& c : controls_)
        if (c.widget->type == Type::progress && c.widget->id == id) {
            SendMessageW(c.window, PBM_SETPOS, std::clamp(value, 0, 100), 0);
            InvalidateRect(c.window, nullptr, FALSE);
            return;
        }
}

std::optional<int> Dialog::sliderValue(Id id) const {
    for (const Control& c : controls_)
        if (c.widget->type == Type::slider && c.widget->id == id) return c.sliderPosition;
    return {};
}

void Dialog::setSliderValue(Id id, int value) {
    for (auto& c : controls_)
        if (c.widget->type == Type::slider && c.widget->id == id) {
            c.setSliderValue(value);
            return;
        }
}

std::optional<Color> Dialog::colorValue(Id id) const {
    for (const Control& c : controls_)
        if (c.widget->type == Type::colorPicker && c.widget->id == id) return c.widget->color;
    return {};
}

void Dialog::setColorValue(Id id, Color value) {
    for (Control& c : controls_) {
        if (c.widget->type != Type::colorPicker || c.widget->id != id) continue;
        ++c.colorRevision;
        c.widget->color = value & 0xffffff;
        c.refreshColorCaption();
        measureContent();
        layout();
        return;
    }
}

win32::CollectionPeer* Dialog::collection(Id id, Type type) const {
    for (auto* item : collections_)
        if (id > 0 && item->widget->id == id && item->widget->type == type) return item->collection.get();
    return nullptr;
}

int Dialog::selectedIndex(Id id) const {
    for (auto* item : collections_) if (item->widget->id == id) return item->collection->selected();
    for (auto* item : tabGroups_)
        if (id > 0 && item->widget->id == id) return item->tabs->selected();
    for (const Control& c : controls_)
        if (c.widget->type == Type::comboBox && c.widget->id == id) return c.committedIndex;
    return -1;
}

void Dialog::setSelectedIndex(Id id, int index) {
    for (auto* item : collections_) if (item->widget->id == id) { item->collection->select(index); return; }
    for (auto* item : tabGroups_) {
        if (id <= 0 || item->widget->id != id) continue;
        item->tabs->select(index);
        return;
    }
    for (auto& c : controls_) {
        if (c.widget->type != Type::comboBox || c.widget->id != id) continue;
        c.setSelectedIndex(index);
        return;
    }
}

bool Dialog::updateText(Id id, const std::wstring& value, bool silent) {
    for (const Control& c : controls_) {
        if (id <= 0 || c.widget->id != id) continue;
        if (text(id) == value) return true;
        const auto type = c.widget->type;
        if (type == Type::colorPicker) {
            c.widget->text = value;
            c.refreshColorCaption();
        } else {
            const Id previous = silentText_;
            if (silent) silentText_ = id;
            const BOOL updated = SetWindowTextW(c.window, value.c_str());
            silentText_ = previous;
            if (!updated) return false;
        }
        if (type == Type::label || win32::isCheckable(type) || type == Type::button ||
            type == Type::groupBox || type == Type::colorPicker) {
            measureContent();
            layout();
        }
        return true;
    }
    return false;
}

void Dialog::focus(Id id) {
    if (HWND item = control(id)) {
        for (auto* section : sections_)
            if (IsChild(section->sectionPage, item) && !checked(section->widget->id)) expand(*section, true);
        for (auto* group : tabGroups_) {
            const int page = group->tabs->pageOf(item);
            if (page >= 0 && group->tabs->selected() != page) group->tabs->select(page);
        }
        SendMessageW(window_, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(item), TRUE);
    }
}

void Dialog::setEnabled(Id id, bool enabled) {
    if (id > 0) actions_.enable(id, enabled);
    HWND child = control(id);
    if (!child) return;
    EnableWindow(child, enabled);
    for (auto* section : sections_) if (section->window == child) EnableWindow(section->sectionPage, enabled);
    for (auto* group : tabGroups_)
        if (group->window == child)
            for (HWND page : group->tabs->pages) EnableWindow(page, enabled);
    for (auto it = scrollAreas_.rbegin(); it != scrollAreas_.rend(); ++it)
        if (IsChild((*it)->window, child)) (*it)->scroll->updateTabStop();
}

bool Dialog::addStepButtons(Control& field) {
    static Widget parts[] = {button(0, L"−"), button(0, L"+")};
    for (size_t i = 0; i < field.stepButtons.size(); ++i) {
        HWND child = CreateWindowExW(0, L"BUTTON", parts[i].text.c_str(), WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            0, 0, 0, 0, field.window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(nextNativeId_++)),
            GetModuleHandleW(nullptr), nullptr);
        if (!child) return false;
        controls_.push_back({&parts[i], child, &form_.theme, &appearance_, &form_.scale, field.style});
        if (!controls_.back().attach()) return false;
        field.stepButtons[i] = &controls_.back();
    }
    field.updateStepButtons();
    return true;
}

bool Dialog::build(Widget& w, Item& item, HWND parent, win32::ScrollArea* host) {
    item.widget = &w;
    if (w.type == Type::space) return true;
    if (w.type == Type::tabs) {
        if (w.options.size() != w.children.size() || w.id < 0 || (w.id && control(w.id))) return false;
        item.tabs = std::make_unique<win32::TabPages>();
        if (!item.tabs->create(parent, nextNativeId_++, w)) return false;
        item.window = item.tabs->header;
        controls_.push_back({&w, item.window, &form_.theme, &appearance_, &form_.scale, w.style});
        if (!controls_.back().attach() || !actions_.attach(item.window, w) || (host && !host->watchChild(item.window))) return false;
        tabGroups_.push_back(&item);
        item.children.resize(w.children.size());
        for (size_t i = 0; i < w.children.size(); ++i)
            if (!build(w.children[i], item.children[i], item.tabs->pages[i], host)) return false;
        return true;
    }
    if (w.type == Type::scrollArea) {
        if (w.children.size() != 1 || w.id < 0 || (w.id && control(w.id))) return false;
        item.children.resize(1);
        item.scroll = std::make_unique<win32::ScrollArea>();
        const wchar_t* name = w.text.empty() ? L"Область прокрутки" : w.text.c_str();
        if (!item.scroll->create(parent, nextNativeId_++, name, host, [this, &item](int width, int height, int offset) {
            place(item.children.front(), 0, -offset, width, height);
        })) return false;
        item.window = item.scroll->window();
        if (!actions_.attach(item.window, w)) return false;
        scrollAreas_.push_back(&item);
        item.style = w.style;
        refreshScrollStyle(item);
        EnableWindow(item.window, w.enabled);
        if (!build(w.children.front(), item.children.front(), item.window, item.scroll.get())) return false;
        item.scroll->updateTabStop();
        return true;
    }
    if (w.type == Type::splitter) {
        if (w.children.size() != 2 || w.id < 0 || (w.id && control(w.id))) return false;
        item.children.resize(2);
        if (!build(w.children[0], item.children[0], parent, host) || (w.id && control(w.id))) return false;
        item.ratio = normalizedRatio(w.split.ratio);
        item.divider = std::make_unique<win32::Divider>();
        const wchar_t* name = w.text.empty() ? L"Разделитель панелей" : w.text.c_str();
        if (!item.divider->create(parent, nextNativeId_++, name, [this, &item](double value) {
            updateSplit(item, value);
        })) return false;
        item.window = item.divider->window();
        if (!actions_.attach(item.window, w)) return false;
        if (host && !host->watchChild(item.window)) return false;
        item.style = w.style;
        item.divider->setAppearance(appearance_, form_.theme, item.style);
        EnableWindow(item.window, w.enabled);
        splits_.push_back(&item);
        return build(w.children[1], item.children[1], parent, host);
    }
    if (w.type == Type::row || w.type == Type::column || w.type == Type::grid || w.type == Type::flow ||
        w.type == Type::frame) {
        if (w.type == Type::frame && w.children.size() != 1) return false;
        item.children.resize(w.children.size());
        for (size_t i = 0; i < w.children.size(); ++i)
            if (!build(w.children[i], item.children[i], parent, host)) return false;
        return true;
    }
    if (w.id < 0 || (w.id == 0 && w.type != Type::label && w.type != Type::groupBox && w.type != Type::toolbar) ||
        (w.id && control(w.id))) return false;
    const wchar_t* cls = L"STATIC";
    DWORD style = WS_CHILD | WS_VISIBLE;
    DWORD extended = 0;
    int nativeId = nextNativeId_++;
    if (nativeId >= 0x8000) return false; // The upper half is reserved for menu commands.
    switch (w.type) {
    case Type::toolbar: {
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_BAR_CLASSES};
        if (!InitCommonControlsEx(&init)) return false;
        cls = TOOLBARCLASSNAMEW;
        style |= WS_CLIPCHILDREN | CCS_NORESIZE | CCS_NOPARENTALIGN | CCS_NODIVIDER | TBSTYLE_FLAT;
        extended = WS_EX_CONTROLPARENT;
        break;
    }
    case Type::groupBox:
        if (w.children.size() != 1) return false;
        cls = L"BUTTON";
        style |= BS_GROUPBOX | WS_CLIPCHILDREN;
        extended = WS_EX_CONTROLPARENT;
        break;
    case Type::label:
        style |= SS_CENTERIMAGE | SS_ENDELLIPSIS;
        break;
    case Type::textField:
    case Type::numberField:
        cls = L"EDIT";
        style |= WS_TABSTOP | ES_AUTOHSCROLL;
        style |= WS_BORDER;
        if (w.numberRange) {
            const auto& range = *w.numberRange;
            if (!std::isfinite(range.minimum) || !std::isfinite(range.maximum) ||
                range.minimum > range.maximum || !std::isfinite(range.step) || range.step <= 0) return false;
            style |= WS_CLIPCHILDREN;
        }
        break;
    case Type::checkBox: case Type::toggleButton:
        cls = L"BUTTON";
        // BS_AUTO3STATE would cycle through mixed on ordinary clicks.
        style |= WS_TABSTOP | (w.type == Type::checkBox ? BS_3STATE : BS_AUTOCHECKBOX);
        if (w.type == Type::toggleButton) style |= BS_PUSHLIKE;
        break;
    case Type::section:
        if (w.children.size() != 1) return false;
        cls = L"BUTTON";
        style |= WS_TABSTOP | BS_PUSHLIKE | BS_AUTOCHECKBOX;
        break;
    case Type::multiline:
        cls = L"EDIT";
        style |= WS_TABSTOP | WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL;
        break;
    case Type::tiles: style|=WS_TABSTOP|SS_NOTIFY; break;
    case Type::list: case Type::table: case Type::tree: case Type::progress: {
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_LISTVIEW_CLASSES | ICC_TREEVIEW_CLASSES | ICC_PROGRESS_CLASS};
        if (!InitCommonControlsEx(&init)) return false;
        if (w.type == Type::progress) cls = PROGRESS_CLASSW;
        else {
            style |= WS_TABSTOP | WS_BORDER;
            if (w.type == Type::tree) {
                cls = WC_TREEVIEWW;
                style |= TVS_HASLINES | TVS_LINESATROOT | TVS_HASBUTTONS | TVS_SHOWSELALWAYS;
            } else {
                cls = WC_LISTVIEWW;
                style |= LVS_REPORT | LVS_OWNERDATA | LVS_SINGLESEL | LVS_SHOWSELALWAYS;
                if (w.type == Type::list) style |= LVS_NOCOLUMNHEADER;
            }
        }
        break;
    }
    case Type::slider: {
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_BAR_CLASSES};
        if (w.sliderMin > w.sliderMax || !InitCommonControlsEx(&init)) return false;
        cls = TRACKBAR_CLASSW;
        style |= WS_TABSTOP | TBS_HORZ | TBS_NOTICKS | TBS_FIXEDLENGTH;
        break;
    }
    case Type::comboBox:
        cls = L"COMBOBOX";
        style |= WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST | CBS_HASSTRINGS | CBS_OWNERDRAWFIXED;
        break;
    case Type::radioButton:
        cls = L"BUTTON";
        style |= BS_AUTORADIOBUTTON;
        if (w.checked) style |= WS_TABSTOP;
        if (w.startsGroup) style |= WS_GROUP;
        break;
    case Type::colorPicker:
        cls = L"BUTTON";
        style |= WS_TABSTOP | BS_PUSHBUTTON;
        break;
    case Type::button:
        cls = L"BUTTON";
        style |= WS_TABSTOP | BS_PUSHBUTTON;
        if (w.role == ButtonRole::accept) { nativeId = IDOK; style |= BS_DEFPUSHBUTTON; }
        if (w.role == ButtonRole::cancel) nativeId = IDCANCEL;
        break;
    default: return false;
    }
    if ((nativeId == IDOK || nativeId == IDCANCEL) && nativeControl(nativeId)) return false;
    if (!controls_.empty() && controls_.back().widget->type == Type::radioButton && w.type != Type::radioButton)
        style |= WS_GROUP;
    item.window = CreateWindowExW(extended, cls, w.text.c_str(), style, 0, 0, 0, 0, parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(nativeId)), GetModuleHandleW(nullptr), nullptr);
    if (!item.window) return false;
    controls_.push_back({&w, item.window, &form_.theme, &appearance_, &form_.scale, w.style});
    if (!controls_.back().attach()) return false;
    if (w.type == Type::textField && form_.onTextNavigate &&
        !SetWindowSubclass(item.window, textNavigation, w.id, reinterpret_cast<DWORD_PTR>(this))) return false;
    item.control = &controls_.back();
    if (!actions_.attach(item.window, w)) return false;
    const auto changed=[this,id=w.id]{ if (form_.onChange) form_.onChange(*this,id); };
    if (w.type==Type::tiles) {
        auto mount=win32::tileHostFactory.load(std::memory_order_relaxed);
        if (!mount) return false;
        auto tile=mount(*item.control);
        if (!tile) return false;
        tile->grid->changed=changed;
        tile->grid->activated=[this,id=w.id]{ if (form_.onAction) form_.onAction(*this,id); };
        tileControls_[w.id]=std::move(tile);
    }
    if (win32::isCollection(w.type)) {
        auto mount=win32::collectionFactory.load(std::memory_order_relaxed);
        if (!mount) return false;
        item.collection=mount();
        item.collection->owner=this;
        collections_.push_back(&item);
        if (!item.collection->initialize(item.window, w)) return false;
        item.collection->changed=changed;
        item.collection->activated=[this,c=item.collection.get(),id=w.id] {
            // Selection notifications are normally posted. Deliver a pending change
            // before activation and let the application replace its model safely.
            const Id target=c->selectionToken();
            if (c->selectionChanged() && form_.onChange) form_.onChange(*this,id);
            if (target && c->selectionToken()==target && form_.onAction) form_.onAction(*this,id);
        };
        item.collection->applyColors(item.control->colors(), appearance_.highContrast);
    }
    if (w.type == Type::progress) SendMessageW(item.window, PBM_SETPOS, w.sliderPosition, 0);
    if (w.type == Type::colorPicker) controls_.back().refreshColorCaption();
    if (w.type == Type::comboBox) {
        for (const auto& option : w.options) {
            if (SendMessageW(item.window, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(option.c_str())) < 0)
                return false;
        }
        controls_.back().setSelectedIndex(w.selectedIndex);
    }
    if (w.type == Type::slider) {
        SendMessageW(item.window, TBM_SETRANGEMIN, FALSE, w.sliderMin);
        SendMessageW(item.window, TBM_SETRANGEMAX, FALSE, w.sliderMax);
        controls_.back().setSliderValue(w.sliderPosition);
    }
    const bool scrolls = win32::isCollection(w.type) || w.type == Type::multiline || w.type == Type::tiles;
    if (host && !host->watchChild(item.window, scrolls || w.type == Type::slider || w.type == Type::comboBox, scrolls)) return false;
    if (w.type == Type::textField || w.type == Type::numberField || w.type == Type::multiline)
        SendMessageW(item.window, EM_SETLIMITTEXT, std::max(1, w.maxLength), 0);
    if (w.type == Type::numberField && w.numberRange && !addStepButtons(controls_.back())) return false;
    if (win32::isCheckable(w.type))
        SendMessageW(item.window, BM_SETCHECK, w.type == Type::checkBox && w.mixed ? BST_INDETERMINATE : w.checked, 0);
    if (!w.enabled) {
        EnableWindow(item.window, FALSE);
        if (w.id > 0) actions_.enable(w.id, false);
    }
    if (w.type == Type::toolbar) {
        item.children.resize(w.children.size());
        for (size_t i = 0; i < w.children.size(); ++i)
            if (!build(w.children[i], item.children[i], item.window, host)) return false;
    }
    if (w.type == Type::section) {
        item.sectionPage = win32::createPage(parent, w.text);
        if (!item.sectionPage) return false;
        sections_.push_back(&item);
        item.children.resize(1);
        if (!build(w.children.front(), item.children.front(), item.sectionPage, host)) return false;
        SendMessageW(item.window, BM_SETCHECK, w.checked, 0);
        ShowWindow(item.sectionPage, w.checked ? SW_SHOWNA : SW_HIDE);
        EnableWindow(item.sectionPage, w.enabled);
    }
    if (w.type == Type::groupBox) {
        item.children.resize(1);
        return build(w.children.front(), item.children.front(), item.window, host);
    }
    return true;
}

void Dialog::measure(Item& item, HDC dc, int lineHeight) {
    const Widget& w = *item.widget;
    if (w.type == Type::frame) {
        auto& child = item.children.front();
        measure(child, dc, lineHeight);
        const auto& b = w.box;
        const int border = 2 * px(std::max(0, b.padding));
        auto dimension = [&](int natural, int low, int high) {
            return std::max(px(low), high > 0 ? std::min(natural + border, px(high)) : natural + border);
        };
        item.minimum = {dimension(child.minimum.cx, b.minWidth, b.maxWidth),
                        dimension(child.minimum.cy, b.minHeight, b.maxHeight)};
        return;
    }
    if (w.type == Type::flow || w.type == Type::grid) {
        const int columns = w.type == Type::flow ? 1 :
            std::min(std::max(1, w.columns), std::max(1, static_cast<int>(item.children.size())));
        SIZE largest{};
        for (auto& child : item.children) {
            measure(child, dc, lineHeight);
            largest.cx = std::max(largest.cx, child.minimum.cx);
            largest.cy = std::max(largest.cy, child.minimum.cy);
        }
        item.minimum.cx = columns * largest.cx + (columns - 1) * px(w.gap);
        item.minimum.cy = w.type == Type::grid ? tiles(item, item.minimum.cx, 0, 0, false) : largest.cy;
        return;
    }
    if (item.sectionPage) {
        auto& child = item.children.front();
        measure(child, dc, lineHeight);
        const auto title = text(w.id);
        SIZE extent{};
        GetTextExtentPoint32W(dc, title.c_str(), static_cast<int>(title.size()), &extent);
        item.groupTop = lineHeight + px(12);
        item.minimum = {extent.cx + px(40), item.groupTop};
        if (checked(w.id)) {
            item.minimum.cx = std::max(item.minimum.cx, child.minimum.cx);
            item.minimum.cy += px(6) + child.minimum.cy;
        }
        return;
    }
    if (w.type == Type::groupBox) {
        auto& child = item.children.front();
        measure(child, dc, lineHeight);
        const auto title = w.id ? text(w.id) : w.text;
        RECT caption{};
        DrawTextW(dc, title.c_str(), static_cast<int>(title.size()), &caption, DT_CALCRECT | DT_SINGLELINE);
        const int pad = px(win32::groupPadding);
        item.groupTop = title.empty() ? pad : lineHeight + px(6);
        item.minimum = {2 * pad + std::max(caption.right, child.minimum.cx), item.groupTop + child.minimum.cy + pad};
        return;
    }
    if (item.tabs) {
        if (item.children.empty()) { item.minimum = {}; return; }
        item.tabs->updateIcons(w,px(16));
        TabCtrl_SetPadding(item.window, px(12), px(6));
        RECT tab{};
        TabCtrl_GetItemRect(item.window, 0, &tab);
        item.tabs->headerHeight = std::max<int>(lineHeight + px(12), tab.bottom + px(2));
        SIZE body{};
        for (auto& page : item.children) {
            measure(page, dc, lineHeight);
            body.cx = std::max(body.cx, page.minimum.cx);
            body.cy = std::max(body.cy, page.minimum.cy);
        }
        item.minimum = {std::max<LONG>(px(96), body.cx), item.tabs->headerHeight + px(12) + body.cy};
        return;
    }
    if (item.scroll) {
        auto& child = item.children.front();
        measure(child, dc, lineHeight);
        const int minHeight = std::max(1, px(w.minViewportHeight));
        const int bar = child.minimum.cy > minHeight ? GetSystemMetricsForDpi(SM_CXVSCROLL, dpi_) : 0;
        item.minimum = {child.minimum.cx + bar, std::min<LONG>(minHeight, child.minimum.cy)};
        return;
    }
    if (item.divider || w.type == Type::row || w.type == Type::toolbar || w.type == Type::column) {
        const bool horizontal = w.type == Type::row || w.type == Type::toolbar || (item.divider && w.splitAxis == Axis::horizontal);
        int along = 0, across = 0;
        for (Item& child : item.children) {
            measure(child, dc, lineHeight);
            int minimum = horizontal ? child.minimum.cx : child.minimum.cy;
            if (item.divider) {
                const int configured = &child == &item.children.front() ? w.split.minFirst : w.split.minSecond;
                minimum = std::max(minimum, px(configured));
            }
            along += minimum;
            across = std::max<int>(across, horizontal ? child.minimum.cy : child.minimum.cx);
        }
        along += px(item.divider ? splitterThickness : w.gap) * std::max(0, static_cast<int>(item.children.size()) - 1);
        item.minimum = horizontal ? SIZE{along, across} : SIZE{across, along};
        return;
    }
    SIZE extent{};
    if (w.type == Type::label || win32::isCheckable(w.type) || w.type == Type::button) {
        const auto caption = w.id ? text(w.id) : w.text;
        GetTextExtentPoint32W(dc, caption.c_str(), static_cast<int>(caption.size()), &extent);
    }
    switch (w.type) {
    case Type::textField:
    case Type::numberField: {
        const int height = lineHeight + px(12);
        item.minimum = {w.numberRange ? px(72) + 2 * height : px(92), height};
        break;
    }
    case Type::colorPicker: {
        const auto caption = w.text + L"  #FFFFFF…";
        GetTextExtentPoint32W(dc, caption.c_str(), static_cast<int>(caption.size()), &extent);
        item.minimum = {extent.cx + px(48), lineHeight + px(14)};
        break;
    }
    case Type::slider:
        if (SendMessageW(item.window, TBM_GETTHUMBLENGTH, 0, 0) != px(20))
            SendMessageW(item.window, TBM_SETTHUMBLENGTH, px(20), 0);
        item.minimum = {px(96), std::max<LONG>(px(28), lineHeight + px(8))};
        break;
    case Type::comboBox: {
        LONG widest = 0;
        for (const auto& option : w.options) {
            GetTextExtentPoint32W(dc, option.c_str(), static_cast<int>(option.size()), &extent);
            widest = std::max(widest, extent.cx);
        }
        const int rowHeight = lineHeight + px(6);
        SendMessageW(item.window, CB_SETITEMHEIGHT, 0, rowHeight);
        SendMessageW(item.window, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), rowHeight);
        RECT r{};
        GetWindowRect(item.window, &r);
        item.minimum = {std::max<LONG>(px(92), widest + px(14) + GetSystemMetricsForDpi(SM_CXVSCROLL, dpi_)),
                        r.bottom - r.top};
        break;
    }
    case Type::checkBox: case Type::radioButton:
        item.minimum = {extent.cx + px(28), std::max(lineHeight, px(18)) + px(4)}; break;
    case Type::button: {
        const LONG height = lineHeight + px(14);
        item.minimum = {w.showsIconOnly() ? height : std::max<LONG>(px(88), extent.cx + px(w.icon ? 48 : 28)), height};
        break;
    }
    case Type::tiles: item.minimum={px(80),px(w.minViewportHeight)}; break;
    case Type::progress: item.minimum = {px(96), px(18)}; break;
    case Type::multiline: item.minimum = {px(100), 3 * lineHeight + px(14)}; break;
    case Type::list: case Type::table: case Type::tree:
        item.minimum = {px(120), 4 * lineHeight + px(w.type == Type::table ? 32 : 12)}; break;
    case Type::toggleButton: item.minimum = {std::max<LONG>(px(88), extent.cx + px(44)), lineHeight + px(14)}; break;
    case Type::label: item.minimum = {extent.cx, lineHeight + px(2)}; break;
    default: item.minimum = {}; break;
    }
}

void Dialog::refreshMetrics() {
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi_);
    metrics.lfMessageFont.lfHeight = static_cast<LONG>(std::lround(metrics.lfMessageFont.lfHeight * form_.scale / 100));
    const HFONT next = CreateFontIndirectW(&metrics.lfMessageFont);
    if (next) {
        for (const Control& c : controls_)
            SendMessageW(c.window, WM_SETFONT, reinterpret_cast<WPARAM>(next), TRUE);
        if (font_) DeleteObject(font_);
        font_ = next;
    }
    measureContent();
}

void Dialog::measureContent() {
    HDC dc = GetDC(window_);
    auto old = SelectObject(dc, font_);
    TEXTMETRICW tm{};
    GetTextMetricsW(dc, &tm);
    measure(root_, dc, tm.tmHeight);
    SelectObject(dc, old);
    ReleaseDC(window_, dc);
}

int Dialog::tiles(Item& item, int width, int x, int y, bool arrange) {
    const auto& w = *item.widget;
    const bool grid = w.type == Type::grid;
    const int count = static_cast<int>(item.children.size());
    if (!count) return 0;
    const int cols = std::clamp(w.columns, 1, count), gap = px(w.gap);
    const int available = std::max(0, width - (cols - 1) * gap);
    int column = 0, left = 0, top = 0, line = 0;
    for (auto& child : item.children) {
        if ((grid && column == cols) || (!grid && column && left + child.minimum.cx > width)) {
            left = column = 0;
            top += line + gap;
            line = 0;
        }
        const int cell = grid ? available / cols + (column < available % cols) :
                               std::min<int>(child.minimum.cx, width);
        const int height = heightAt(child, cell);
        if (arrange) place(child, x + left, y + top, cell, height);
        line = std::max(line, height);
        left += cell + gap;
        ++column;
    }
    return top + line;
}

int Dialog::preferredWidth(const Item& item) const {
    const auto& w = *item.widget;
    if (w.type == Type::flow || w.type == Type::row || w.type == Type::toolbar) {
        int width = px(w.gap) * std::max(0, static_cast<int>(item.children.size()) - 1);
        for (const auto& child : item.children) width += preferredWidth(child);
        return width;
    }
    int width = item.minimum.cx;
    if (w.type == Type::column || item.sectionPage)
        for (const auto& child : item.children) width = std::max(width, preferredWidth(child));
    return width;
}

int Dialog::heightAt(Item& item, int width) {
    const auto& w = *item.widget;
    if (w.type == Type::flow || w.type == Type::grid) return tiles(item, width, 0, 0, false);
    if (w.type == Type::column) {
        int height = px(w.gap) * std::max(0, static_cast<int>(item.children.size()) - 1);
        for (auto& child : item.children) height += heightAt(child, width);
        return height;
    }
    if (w.type == Type::row || w.type == Type::toolbar) {
        int extra = std::max<int>(0, width - item.minimum.cx);
        auto grow = std::count_if(item.children.begin(), item.children.end(), [](const Item& c) { return c.widget->grow; });
        int height = 0;
        for (auto& child : item.children) {
            const int share = child.widget->grow ? extra / static_cast<int>(grow--) : 0;
            extra -= share;
            height = std::max(height, heightAt(child, child.minimum.cx + share));
        }
        return height;
    }
    if (item.tabs && !item.children.empty()) {
        int body = 0;
        for (auto& page : item.children) body = std::max(body, heightAt(page, width));
        return item.tabs->headerHeight + px(12) + body;
    }
    if (item.sectionPage && checked(w.id)) return item.groupTop + px(6) + heightAt(item.children.front(), width);
    if (w.type == Type::groupBox) {
        const int pad = px(win32::groupPadding);
        return item.groupTop + pad + heightAt(item.children.front(), std::max(0, width - 2 * pad));
    }
    if (w.type == Type::frame) {
        const auto& b = w.box;
        const int pad = 2 * px(std::max(0, b.padding));
        if (b.maxWidth > 0) width = std::min(width, px(std::max(b.minWidth, b.maxWidth)));
        int height = heightAt(item.children.front(), std::max(0, width - pad)) + pad;
        if (b.maxHeight > 0) height = std::min(height, px(b.maxHeight));
        return std::max(height, px(b.minHeight));
    }
    return item.minimum.cy;
}

void Dialog::place(Item& item, int x, int y, int width, int height) {
    const auto& w = *item.widget;
    if (w.type == Type::grid || w.type == Type::flow) {
        tiles(item, width, x, y, true);
        return;
    }
    if (w.type == Type::frame) {
        const auto& b = w.box;
        const int pad = px(std::max(0, b.padding));
        auto fit = [&](int& origin, int extent, int natural, int minimum, int maximum, Align align) {
            int size = align == Align::stretch ? extent : std::max(px(minimum), natural);
            if (maximum > 0) size = std::min(size, px(std::max(minimum, maximum)));
            size = std::clamp(size, 0, extent);
            if (align == Align::end) origin += extent - size;
            if (align == Align::center) origin += (extent - size) / 2;
            return size;
        };
        width = fit(x, width, preferredWidth(item.children.front()) + 2 * pad, b.minWidth, b.maxWidth, b.horizontal);
        height = fit(y, height, heightAt(item, width), b.minHeight, b.maxHeight, b.vertical);
        place(item.children.front(), x + std::min(pad, width), y + std::min(pad, height),
              std::max(0, width - 2 * pad), std::max(0, height - 2 * pad));
        return;
    }
    if (item.sectionPage) {
        const int head = std::min(item.groupTop, height);
        SetWindowPos(item.window, nullptr, x, y, width, head, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
        if (checked(w.id)) {
            const int top = std::min(height, head + px(6));
            SetWindowPos(item.sectionPage, nullptr, x, y + top, width, height - top,
                         SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
            place(item.children.front(), 0, 0, width, height - top);
        }
        return;
    }
    if (item.widget->type == Type::groupBox) {
        SetWindowPos(item.window, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
        const int pad = px(win32::groupPadding);
        place(item.children.front(), pad, item.groupTop, std::max(0, width - 2 * pad),
              std::max(0, height - item.groupTop - pad));
        return;
    }
    if (item.tabs) {
        const int header = std::min(height, item.tabs->headerHeight);
        SetWindowPos(item.window, nullptr, x, y, width, header, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
        const int top = std::min(height, header + px(12));
        for (size_t i = 0; i < item.children.size(); ++i) {
            SetWindowPos(item.tabs->pages[i], nullptr, x, y + top, width, height - top,
                         SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
            place(item.children[i], 0, 0, width, height - top);
        }
        return;
    }
    if (item.scroll) {
        auto& child = item.children.front();
        int content = heightAt(child, width);
        if (content > height) content = heightAt(child, std::max(0, width - GetSystemMetricsForDpi(SM_CXVSCROLL, dpi_)));
        item.scroll->arrange(x, y, width, height, content, dpi_ * form_.scale / 9600.);
        return;
    }
    if (item.divider) {
        const bool horizontal = w.splitAxis == Axis::horizontal;
        auto& first = item.children[0];
        auto& second = item.children[1];
        const auto range = splitRange(horizontal ? width : height, px(splitterThickness),
            std::max<int>(px(w.split.minFirst), horizontal ? first.minimum.cx : first.minimum.cy),
            std::max<int>(px(w.split.minSecond), horizontal ? second.minimum.cx : second.minimum.cy));
        const int a = range.first(item.ratio), b = range.available - a;
        item.divider->arrange({x, y, x + width, y + height}, w.splitAxis, range, item.ratio, 1);
        if (horizontal) {
            place(first, x, y, a, height);
            place(second, x + a + range.handle, y, b, height);
        } else {
            place(first, x, y, width, a);
            place(second, x, y + a + range.handle, width, b);
        }
        return;
    }
    if (w.type == Type::toolbar) {
        SetWindowPos(item.window, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
        x = y = 0;
    } else if (item.window) {
        // A Win32 combo takes the expanded height in SetWindowPos, while layout reserves only its field.
        if (item.widget->type == Type::comboBox) {
            const auto rows = std::clamp<size_t>(item.widget->options.size(), 1, 8);
            const int rowHeight = static_cast<int>(SendMessageW(item.window, CB_GETITEMHEIGHT, 0, 0));
            height += static_cast<int>(rows) * rowHeight + 2 * GetSystemMetricsForDpi(SM_CYEDGE, dpi_);
        }
        // Siblings move through each other's old bounds during layout. Repaint the new client area.
        SetWindowPos(item.window, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
        if (item.collection) item.collection->arrange(dpi_ * form_.scale / 9600.);
        return;
    }
    const bool horizontal = w.type == Type::row || w.type == Type::toolbar;
    int extra = std::max<int>(0, horizontal ? width - item.minimum.cx : height - heightAt(item, width));
    int growing = static_cast<int>(std::count_if(item.children.begin(), item.children.end(),
        [](const Item& child) { return child.widget->grow; }));
    detail::FormAxis axis{extra, growing};
    const int end = horizontal ? x + width : y + height;
    for (Item& child : item.children) {
        const int length = axis.take(horizontal ? child.minimum.cx : heightAt(child, width),
                                     child.widget->grow, end - (horizontal ? x : y));
        if (horizontal) {
            const bool fillHeight = child.divider || child.scroll || child.tabs || child.collection ||
                child.widget->type == Type::groupBox || child.widget->type == Type::frame;
            const int childHeight = fillHeight ? height : std::min(height, heightAt(child, length));
            place(child, x, y + (height - childHeight) / 2, length, childHeight);
            x += length + px(item.widget->gap);
        } else {
            place(child, x, y, width, length);
            y += length + px(item.widget->gap);
        }
    }
}

void Dialog::layout() {
    RECT r{};
    GetClientRect(window_, &r);
    int pad = px(form_.padding);
    place(root_, pad, pad, std::max(0L, r.right - 2 * pad), std::max(0L, r.bottom - 2 * pad));
}

SIZE Dialog::frameSize(int width, int height) {
    const int padding = 2 * px(form_.padding);
    const int clientWidth = std::max<int>(width, root_.minimum.cx + padding);
    RECT r{0, 0, clientWidth, std::max(height, heightAt(root_, clientWidth - padding) + padding)};
    AdjustWindowRectExForDpi(&r, static_cast<DWORD>(GetWindowLongPtrW(window_, GWL_STYLE)), GetMenu(window_) != nullptr,
        static_cast<DWORD>(GetWindowLongPtrW(window_, GWL_EXSTYLE)), dpi_);
    return {r.right - r.left, r.bottom - r.top};
}

void Dialog::resizeAt(POINT origin, SIZE size, bool center) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(MonitorFromPoint(origin, MONITOR_DEFAULTTONEAREST), &info);
    const auto& r = info.rcWork;
    if (center) {
        origin = {r.left + (r.right - r.left - size.cx) / 2, r.top + (r.bottom - r.top - size.cy) / 2};
    }
    origin.x = std::clamp(origin.x, r.left, std::max(r.left, r.right - size.cx));
    origin.y = std::clamp(origin.y, r.top, std::max(r.top, r.bottom - size.cy));
    SetWindowPos(window_, nullptr, origin.x, origin.y, size.cx, size.cy, SWP_NOZORDER | SWP_NOACTIVATE);
}

void Dialog::setScale(double percent) {
    if (!std::isfinite(percent) || percent <= 0 || percent == form_.scale) return;
    RECT frame{}, client{};
    GetWindowRect(window_, &frame);
    GetClientRect(window_, &client);
    const double ratio = percent / form_.scale;
    form_.scale = percent;
    refreshMetrics();
    if (!embedded_ && !IsZoomed(window_)) {
        const auto size = frameSize(static_cast<int>(std::lround(client.right * ratio)),
                                    static_cast<int>(std::lround(client.bottom * ratio)));
        resizeAt({frame.left, frame.top}, size, false);
    }
    layout();
}

void Dialog::setTopmost(bool enabled) {
    if (embedded_) return;
    SetWindowPos(window_, enabled ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void Dialog::clearBrushes() {
    for (auto entry : brushes_) DeleteObject(entry.second);
    brushes_.clear();
}

void Dialog::setStyle(Id id, std::shared_ptr<const ControlStyle> style) {
    if (auto* item = splitItem(id)) {
        item->style = std::move(style);
        item->divider->setAppearance(appearance_, form_.theme, item->style);
        return;
    }
    for (auto* item : scrollAreas_) {
        if (id <= 0 || item->widget->id != id) continue;
        item->style = std::move(style);
        refreshScrollStyle(*item);
        return;
    }
    for (auto& c : controls_) {
        if (id <= 0 || c.widget->id != id) continue;
        c.style = std::move(style);
        for (auto* part : c.stepButtons)
            if (part) part->style = c.style;
        for (auto* item : collections_) if (item->window == c.window)
            item->collection->applyColors(c.colors(), appearance_.highContrast);
        clearBrushes();
        RedrawWindow(c.window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
        return;
    }
}

std::optional<Color> Dialog::chooseColor(Color initial) {
    CHOOSECOLORW chooser{};
    chooser.lStructSize = sizeof(chooser);
    chooser.hwndOwner = GetAncestor(window_, GA_ROOT);
    chooser.rgbResult = win32::native(initial);
    chooser.lpCustColors = customColors_;
    chooser.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&chooser)) return {};
    return (Color(GetRValue(chooser.rgbResult)) << 16) | (Color(GetGValue(chooser.rgbResult)) << 8) |
           GetBValue(chooser.rgbResult);
}
HBRUSH Dialog::brush(Color color) {
    auto& cached = brushes_[color];
    if (!cached) cached = CreateSolidBrush(win32::native(color));
    return cached;
}

void Dialog::refreshTheme() {
    appearance_ = win32::resolve(form_.theme);
    clearBrushes();
    if (!embedded_) win32::applyCaption(window_, appearance_);
    for (auto* item : splits_) item->divider->setAppearance(appearance_, form_.theme, item->style);
    for (auto* item : scrollAreas_) refreshScrollStyle(*item);
    for (auto* item : collections_) item->collection->applyColors(item->control->colors(), appearance_.highContrast);
    RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

void Dialog::refreshScrollStyle(Item& item) {
    auto it = form_.theme.controls.find(Type::scrollArea);
    const auto paint = controlPaint(appearance_.colors, Type::scrollArea,
        it == form_.theme.controls.end() ? nullptr : &it->second, item.style.get(), {});
    item.scroll->setBackground(appearance_.highContrast ? GetSysColor(COLOR_BTNFACE) : win32::native(paint.background));
}

bool Dialog::wheelAt(POINT screen, int delta) {
    // The focus may be in a different pane. Resolve the viewport beneath the pointer.
    for (HWND hit = WindowFromPoint(screen); hit && hit != window_; hit = GetParent(hit)) {
        for (auto* item : scrollAreas_)
            if (item->window == hit && IsWindowEnabled(hit)) return item->scroll->wheel(delta);
    }
    return false;
}

bool Dialog::initialize(HWND window) {
    window_ = window;
    dpi_ = GetDpiForWindow(window);
    if (form_.onFiles) files_.attach(window,[this](int x,int y) {
        POINT p{x,y}; ScreenToClient(window_,&p);
        return xn::detail::FileHit{&form_.onFiles,MulDiv(p.x,96,dpi_),MulDiv(p.y,96,dpi_)};
    });
    SetDialogDpiChangeBehavior(window, DDC_DISABLE_ALL, DDC_DISABLE_ALL);
    refreshTheme();
    if (!actions_.initialize(window, form_.menus)) return false;
    if (!build(form_.content, root_, window)) return false;
    refreshMetrics();
    ready_ = true;
    if (!embedded_) {
        POINT cursor{};
        GetCursorPos(&cursor);
        if (form_.popupAt) cursor={form_.popupAt->x,form_.popupAt->y};
        resizeAt(cursor, frameSize(px(form_.width), px(form_.height)), !form_.popupAt);
    }
    layout();
    setTitle(form_.title);
    setTopmost(form_.topmost);
    if (nativeControl(IDOK)) SendMessageW(window, DM_SETDEFID, IDOK, 0);
    return true;
}

LRESULT CALLBACK Dialog::textNavigation(HWND window, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(window, textNavigation, id);
    if ((msg == WM_GETDLGCODE || msg == WM_KEYDOWN) && (wp == VK_UP || wp == VK_DOWN) &&
        GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_SHIFT) >= 0 && GetKeyState(VK_MENU) >= 0) {
        if (msg == WM_GETDLGCODE) return DefSubclassProc(window, msg, wp, lp) | DLGC_WANTARROWS;
        auto* self = reinterpret_cast<Dialog*>(data);
        self->form_.onTextNavigate(*self, static_cast<Id>(id), wp == VK_UP ? -1 : 1);
        return 0;
    }
    return DefSubclassProc(window, msg, wp, lp);
}

INT_PTR CALLBACK Dialog::procedure(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = reinterpret_cast<Dialog*>(GetWindowLongPtrW(window, DWLP_USER));
    if (msg == WM_INITDIALOG) {
        self = reinterpret_cast<Dialog*>(lp);
        SetWindowLongPtrW(window, DWLP_USER, lp);
        if (!self->initialize(window)) {
            if (self->embedded_) DestroyWindow(window);
            else self->closeWithResult(1);
        }
        else if (!self->embedded_) {
            HWND first = GetNextDlgTabItem(window, nullptr, FALSE);
            if (first) { SetFocus(first); return FALSE; }
        }
        return !self->embedded_;
    }
    if (self && msg == WM_NCDESTROY) {
        self->files_.detach();
        self->actions_.detach();
        self->window_ = nullptr;
        SetWindowLongPtrW(window, DWLP_USER, 0);
        return FALSE;
    }
    if (!self || !self->ready_) return FALSE;
    switch (msg) {
    case WM_CONTEXTMENU:
        return self->actions_.popup(reinterpret_cast<HWND>(wp), {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}) ? TRUE : FALSE;
    case collectionChanged:
        for (auto* item : self->collections_) {
            if (item->window != reinterpret_cast<HWND>(lp)) continue;
            if (item->collection->selectionChanged() && self->form_.onChange)
                self->form_.onChange(*self, item->widget->id);
            return TRUE;
        }
        return FALSE;
    case WM_HSCROLL:
        for (auto& c : self->controls_) {
            if (c.window != reinterpret_cast<HWND>(lp) || c.widget->type != Type::slider) continue;
            const int position = static_cast<int>(SendMessageW(c.window, TBM_GETPOS, 0, 0));
            if (position != c.sliderPosition) {
                c.sliderPosition = position;
                InvalidateRect(c.window, nullptr, FALSE);
                if (self->form_.onChange) self->form_.onChange(*self, c.widget->id);
            }
            return TRUE;
        }
        return FALSE;
    case WM_NOTIFY: {
        auto& notification = *reinterpret_cast<NMHDR*>(lp);
        for (auto* item : self->collections_) {
            if (item->window != notification.hwndFrom) continue;
            const auto code = notification.code;
            if (code == LVN_ITEMCHANGED || code == TVN_SELCHANGEDW || code == LVN_ODSTATECHANGED)
                PostMessageW(window, collectionChanged, 0, reinterpret_cast<LPARAM>(item->window));
            const auto result = item->collection->notify(notification);
            SetWindowLongPtrW(window, DWLP_MSGRESULT, result);
            return TRUE;
        }
        if (notification.code != TCN_SELCHANGE) return FALSE;
        for (auto* item : self->tabGroups_) {
            if (item->window != notification.hwndFrom) continue;
            item->tabs->showSelection();
            if (self->form_.onChange && item->widget->id)
                self->form_.onChange(*self, item->widget->id);
            return TRUE;
        }
        return FALSE;
    }
    case WM_DRAWITEM: {
        const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
        if (item.CtlType != ODT_COMBOBOX) return FALSE;
        for (const Control& c : self->controls_) {
            if (c.window == item.hwndItem) { c.drawComboItem(item); return TRUE; }
        }
        return FALSE;
    }
    case WM_MOUSEWHEEL:
        return self->wheelAt({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}, GET_WHEEL_DELTA_WPARAM(wp)) ? TRUE : FALSE;
    case WM_THEMECHANGED: case WM_SETTINGCHANGE: case WM_SYSCOLORCHANGE:
        self->refreshTheme();
        return FALSE;
    case WM_CTLCOLORDLG:
        if (self->appearance_.highContrast) return FALSE;
        return reinterpret_cast<INT_PTR>(self->brush(self->appearance_.colors.background));
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORBTN: {
        if (self->appearance_.highContrast) return FALSE;
        for (const Control& c : self->controls_) {
            if (c.window != reinterpret_cast<HWND>(lp)) continue;
            auto paint = c.colors();
            HDC dc = reinterpret_cast<HDC>(wp);
            SetBkColor(dc, win32::native(paint.background));
            SetTextColor(dc, win32::native(paint.text));
            return reinterpret_cast<INT_PTR>(self->brush(paint.background));
        }
        return FALSE;
    }
    case WM_GETMINMAXINFO: {
        if (self->embedded_) return FALSE;
        const SIZE minimum = self->frameSize(0, 0);
        reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize = {minimum.cx, minimum.cy};
        return TRUE;
    }
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            self->layout();
            if (!self->embedded_) RedrawWindow(window, nullptr, nullptr, RDW_ALLCHILDREN | RDW_UPDATENOW);
        }
        return TRUE;
    case WM_WINDOWPOSCHANGED:
    case WM_DPICHANGED_AFTERPARENT:
        if (!self->embedded_) return FALSE;
        // SetParent can move the existing form to a host on another display.
        if (const auto dpi = GetDpiForWindow(window); dpi && dpi != self->dpi_) {
            self->dpi_ = dpi;
            self->refreshMetrics();
            self->layout();
        }
        return FALSE;
    case WM_DPICHANGED: {
        if (self->embedded_) return FALSE;
        self->dpi_ = HIWORD(wp);
        self->refreshMetrics();
        auto& r = *reinterpret_cast<RECT*>(lp);
        auto minimum = self->frameSize(0, 0);
        SetWindowPos(window, nullptr, r.left, r.top, std::max(r.right - r.left, minimum.cx),
                     std::max(r.bottom - r.top, minimum.cy), SWP_NOZORDER | SWP_NOACTIVATE);
        self->layout();
        return TRUE;
    }
    case WM_CLOSE:
        self->close();
        return TRUE;
    case WM_COMMAND: {
        if (!lp) {
            const Id action = self->actions_.command(LOWORD(wp));
            if (action) {
                HWND button = self->control(action);
                if ((!button || IsWindowEnabled(button)) && self->form_.onAction) self->form_.onAction(*self, action);
                return TRUE;
            }
        }
        HWND child = lp ? reinterpret_cast<HWND>(lp) : self->nativeControl(LOWORD(wp));
        if (!child && LOWORD(wp) == IDCANCEL) {
            if (!self->embedded_) self->close();
            return TRUE;
        }
        for (auto& c : self->controls_) {
            if (c.window != child || !IsWindowEnabled(child)) continue;
            const auto code = HIWORD(wp);
            if (c.stepButtons[1] && code == EN_CHANGE) c.updateStepButtons();
            if (code == EN_CHANGE && self->silentText_ && self->silentText_ == c.widget->id) return TRUE;
            if (c.widget->type == Type::comboBox) {
                if (c.comboNotification(code) && self->form_.onChange) self->form_.onChange(*self, c.widget->id);
            } else if (c.widget->type == Type::checkBox && code == BN_CLICKED) {
                const bool checked = SendMessageW(child,BM_GETCHECK,0,0) == BST_CHECKED;
                SendMessageW(child,BM_SETCHECK,checked ? BST_UNCHECKED : BST_CHECKED,0);
                if (self->form_.onChange) self->form_.onChange(*self,c.widget->id);
            } else if (c.widget->type == Type::section && code == BN_CLICKED) {
                for (auto* item : self->sections_) if (item->window == child)
                    self->expand(*item, self->checked(c.widget->id));
                if (self->form_.onChange) self->form_.onChange(*self, c.widget->id);
            } else if (c.widget->type == Type::colorPicker && code == BN_CLICKED && IsWindowVisible(child)) {
                // Another host can select a different object while the chooser is open.
                const auto revision = c.colorRevision;
                if (auto value = self->chooseColor(c.widget->color);
                    value && revision == c.colorRevision && *value != c.widget->color) {
                    self->setColorValue(c.widget->id, *value);
                    if (self->form_.onChange) self->form_.onChange(*self, c.widget->id);
                }
            } else if (c.widget->type == Type::button && code == BN_CLICKED) {
                if (!IsWindowVisible(child)) return TRUE;
                if (self->form_.onAction) self->form_.onAction(*self, c.widget->id);
                else if (c.widget->role == ButtonRole::cancel) self->close();
            } else if (self->form_.onChange &&
                ((win32::isCheckable(c.widget->type) && code == BN_CLICKED) ||
                 ((c.widget->type == Type::textField || c.widget->type == Type::numberField ||
                   c.widget->type == Type::multiline) && code == EN_CHANGE))) {
                self->form_.onChange(*self, c.widget->id);
            }
            return TRUE;
        }
        return FALSE;
    }
    }
    return FALSE;
}

int runWindow(Form form, HWND owner) {
    if (!std::isfinite(form.scale) || form.scale <= 0) return 1;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    struct alignas(DWORD) { DLGTEMPLATE header; WORD menu, cls, title; } dialog{};
    dialog.header.style = (owner && form.popupAt ? WS_POPUP | WS_BORDER : WS_OVERLAPPEDWINDOW) | WS_CLIPCHILDREN;
    dialog.header.cx = 200;
    dialog.header.cy = 120;
    Dialog state(std::move(form));
    const auto result = DialogBoxIndirectParamW(GetModuleHandleW(nullptr), &dialog.header, owner,
                                               Dialog::procedure, reinterpret_cast<LPARAM>(&state));
    return result < 0 ? 1 : static_cast<int>(result);
}
} // namespace

std::unique_ptr<win32::EmbeddedForm> win32::embed(HWND parent, Form form) {
    if (!parent || !std::isfinite(form.scale) || form.scale <= 0 || !form.menus.empty()) return {};
    struct alignas(DWORD) { DLGTEMPLATE header; WORD menu, cls, title; } child{};
    child.header.style = WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | DS_CONTROL;
    child.header.dwExtendedStyle = WS_EX_CONTROLPARENT;
    auto state = std::make_unique<Dialog>(std::move(form), true);
    if (!CreateDialogIndirectParamW(GetModuleHandleW(nullptr), &child.header, parent,
            Dialog::procedure, reinterpret_cast<LPARAM>(state.get())) || !state->window()) return {};
    return state;
}

int run(Form form) { return runWindow(std::move(form), nullptr); }
int FormView::showDialog(Form form) { return run(std::move(form)); }

} // namespace xn::ui
