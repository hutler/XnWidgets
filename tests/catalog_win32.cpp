#define UNICODE
#define _UNICODE
#define NOMINMAX
#include "win32_demo.hpp"
#include "xn/ui.hpp"
#include <commctrl.h>
#include <array>
#include <exception>
#include <utility>

namespace {
using namespace xn::ui;
using win32test::require;
using win32test::bounds;
enum Fields { step = 1, fold, note, amount, list, tree, table, a, b, c, check, accept };
constexpr wchar_t title[] = L"XnWidgets catalogue test";
bool owned = false;
bool menuOpened = false;

void CALLBACK chooseFirst(HWND, UINT, UINT_PTR timer, DWORD) {
    GUITHREADINFO info{sizeof(info)};
    if (!GetGUIThreadInfo(GetCurrentThreadId(), &info) || !(info.flags & GUI_INMENUMODE)) return;
    KillTimer(nullptr, timer);
    menuOpened = true;
    PostMessageW(info.hwndMenuOwner, WM_KEYDOWN, VK_DOWN, 1);
    PostMessageW(info.hwndMenuOwner, WM_KEYDOWN, VK_RETURN, 1);
}

void CALLBACK closeChild(HWND, UINT, UINT_PTR timer, DWORD) {
    HWND dialog = FindWindowW(L"#32770", L"Child");
    if (!dialog) return;
    KillTimer(nullptr, timer);
    HWND parent = FindWindowW(L"#32770", title);
    owned = GetWindow(dialog, GW_OWNER) == parent && !IsWindowEnabled(parent);
    SendMessageW(GetDlgItem(dialog, IDOK), BM_CLICK, 0, 0);
}
void CALLBACK start(HWND, UINT, UINT_PTR timer, DWORD) {
    KillTimer(nullptr, timer);
    SendMessageW(GetDlgItem(FindWindowW(L"#32770", title), IDOK), BM_CLICK, 0, 0);
}
void drain(HWND root) {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (!IsDialogMessageW(root, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
}

bool headerShowsCaption(HWND tableWindow) {
    HWND header = ListView_GetHeader(tableWindow);
    RECT rect{};
    if (!header || !Header_GetItemRect(header, 0, &rect)) return false;
    HDC src = GetDC(header), dc = CreateCompatibleDC(src);
    auto bitmap = CreateCompatibleBitmap(src, rect.right, rect.bottom);
    auto old = SelectObject(dc, bitmap);
    SendMessageW(header, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(dc), PRF_CLIENT);
    const auto background = GetPixel(dc, rect.right - 4, rect.bottom / 2);
    bool ink = false;
    for (int y = 3; y < rect.bottom - 3 && !ink; ++y)
        for (int x = 3; x < rect.right / 2; ++x)
            if (GetPixel(dc, x, y) != background) { ink = true; break; }
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    ReleaseDC(header, src);
    return ink;
}

void checkCatalogue() {
    int calls = 0, commands = 0;
    std::vector<Id> changes;
    Form form;
    form.width = 610;
    form.title = title;
    Command action{step, L"Advance", {L'K'}, L"Increase the value"};
    form.menus = {{L"Commands", {action}}};
    auto memo = multilineField(note, L"Alpha\r\nBeta");
    memo.contextMenu = {action};
    TableModel model{{{L"N", 80}, {L"Name", 120}}, 100000, [&](int row, int) {
        ++calls; return L"Row " + std::to_wstring(row);
    }};
    BoxLayout narrow;
    narrow.maxWidth = 250;
    narrow.horizontal = Align::end;
    auto closedIcon = std::make_shared<Icon>(Icon{2, 1, {0xfffe7441, 0x8048beef}});
    auto openIcon = std::make_shared<Icon>(Icon{1, 1, {0xff47ab33}});
    form.content = column({toolbar({action}), section(fold, L"Notes", std::move(memo), false),
        frame(flow({button(a,L"A"),button(b,L"B"),button(c,L"C")}), narrow),
        grid(2,{listBox(list,{L"One",L"Two",L"Three"},0),
                treeView(tree,{{-1,L"Root",closedIcon,openIcon},{0,L"Branch",closedIcon,openIcon},{1,L"Leaf"}},-1)}),
        tableView(table,std::move(model)), progressBar(amount, -5), button(check,L"Test",ButtonRole::accept)});
    form.onChange = [&](FormView&, Id id) { changes.push_back(id); };
    bool ran = false;
    std::exception_ptr failure;
    form.onAction = [&](FormView& view, Id id) {
        if (id == step) { ++commands; view.setProgressValue(amount, commands * 10); return; }
        ran = true;
        try {
            HWND root = FindWindowW(L"#32770", title);
            HWND bar = FindWindowExW(root, nullptr, TOOLBARCLASSNAMEW, nullptr);
            HWND tool = FindWindowExW(bar, nullptr, L"Button", L"Advance");
            require(bar && tool && GetSubMenu(GetMenu(root), 0), "menu and native toolbar");
            HWND tips = FindWindowExW(nullptr, nullptr, TOOLTIPS_CLASSW, nullptr);
            while (tips && GetWindow(tips, GW_OWNER) != root)
                tips = FindWindowExW(nullptr, tips, TOOLTIPS_CLASSW, nullptr);
            TTTOOLINFOW tip{TTTOOLINFOW_V1_SIZE};
            tip.uId = reinterpret_cast<UINT_PTR>(tool);
            tip.hwnd = bar;
            wchar_t help[128]{};
            tip.lpszText = help;
            require(tips && SendMessageW(tips, TTM_GETTOOLINFOW, 0, reinterpret_cast<LPARAM>(&tip)) &&
                    std::wstring(tip.lpszText) == action.tooltip, "tooltip is registered for the toolbar button");
            require(view.progressValue(amount) == 0, "progress initial clamp");
            SendMessageW(tool, BM_CLICK, 0, 0);
            SendMessageW(root, WM_COMMAND, GetMenuItemID(GetSubMenu(GetMenu(root), 0), 0), 0);
            require(commands == 2 && view.progressValue(amount) == 20, "toolbar and menu share one action");
            view.focus(step);
            std::array<BYTE, 256> original{}, pressed{};
            GetKeyboardState(original.data());
            pressed = original;
            pressed[VK_CONTROL] = 0x80;
            SetKeyboardState(pressed.data());
            PostMessageW(tool, WM_KEYDOWN, L'K', 1);
            drain(root);
            SetKeyboardState(original.data());
            require(commands == 3, "Ctrl+K dispatches once");
            view.setProgressValue(amount, 150);
            require(view.progressValue(amount) == 100, "progress upper bound");
            view.focus(note);
            HWND edit = GetFocus();
            require(view.checked(fold) && IsWindowVisible(edit) && view.text(note) == L"Alpha\r\nBeta",
                    "focusing a hidden multiline field expands the section");
            view.setChecked(fold, false);
            require(!IsWindowVisible(edit) && IsWindowVisible(GetFocus()), "collapse moves focus to the header");
            SendMessageW(GetFocus(), BM_CLICK, 0, 0);
            require(IsWindowVisible(edit) && changes == std::vector<Id>{fold}, "user expansion notifies once");
            require(SetTimer(nullptr, 0, 40, chooseFirst) != 0, "schedule keyboard context menu selection");
            SendMessageW(edit, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(edit), MAKELPARAM(-1,-1));
            require(menuOpened && commands == 4, "keyboard context menu dispatches its selected action");
            view.focus(a); RECT first = bounds(GetFocus());
            view.focus(b); RECT second = bounds(GetFocus());
            view.focus(c); RECT third = bounds(GetFocus());
            require(first.top == second.top && third.top >= first.bottom && first.left == third.left,
                    "flow wraps at the frame's maximum width");
            view.focus(list); HWND lv = GetFocus();
            view.focus(tree); HWND tv = GetFocus();
            require(bounds(lv).top == bounds(tv).top && bounds(lv).right < bounds(tv).left, "grid cells fit side by side");
            require(TreeView_GetCount(tv) == 1, "collapsed branches do not allocate native child items");
            auto imageOf = [&](HTREEITEM handle) {
                TVITEMW item{};
                item.mask = TVIF_IMAGE | TVIF_SELECTEDIMAGE;
                item.hItem = handle;
                require(TreeView_GetItem(tv, &item) && item.iImage == item.iSelectedImage, "selected and normal images agree");
                return item.iImage;
            };
            const auto rootNode = TreeView_GetRoot(tv);
            const auto images = TreeView_GetImageList(tv, TVSIL_NORMAL);
            int before = 0, after = 0, cy = 0;
            require(images && ImageList_GetImageCount(images) == 2 && ImageList_GetIconSize(images,&before,&cy) &&
                    imageOf(rootNode) == 0, "closed tree nodes share cached icons");
            view.setSelectedIndex(tree, 2);
            require(view.selectedIndex(tree) == 2 && TreeView_GetCount(tv) == 3, "selecting a leaf expands the ancestor path");
            require(imageOf(rootNode) == 1 && imageOf(TreeView_GetSelection(tv)) == I_IMAGENONE,
                    "expanded icon and a leaf without an icon");
            view.setScale(125);
            require(ImageList_GetIconSize(TreeView_GetImageList(tv,TVSIL_NORMAL),&after,&cy) && after > before &&
                    imageOf(rootNode) == 1 && view.selectedIndex(tree) == 2, "scale rebuilds icons without losing selection");
            TreeView_Expand(tv,rootNode,TVE_COLLAPSE);
            require(imageOf(rootNode) == 0, "collapsed icon restored");
            view.focus(table); HWND data = GetFocus();
            require(headerShowsCaption(data), "first table column paints its caption inside the header");
            require(ListView_GetItemCount(data) == 100000 && GetWindowLongPtrW(data, GWL_STYLE) & LVS_OWNERDATA,
                    "large table has virtual rows");
            view.setSelectedIndex(table, 99998);
            drain(root);
            changes.clear();
            SendMessageW(data, WM_KEYDOWN, VK_DOWN, 0);
            drain(root);
            require(view.selectedIndex(table) == 99999 && changes == std::vector<Id>{table}, "keyboard selection in virtual rows");
            RedrawWindow(data, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
            require(calls > 0 && calls < 2000, "table fetches visible cells on demand");
            view.focus(list);
            SendMessageW(lv, WM_KEYDOWN, VK_DOWN, 0);
            drain(root);
            require(view.selectedIndex(list) == 1, "keyboard selection in list");
            Form child;
            child.title = L"Child";
            child.content = button(accept,L"OK",ButtonRole::accept);
            child.onAction = [](FormView& v, Id) { v.closeWithResult(7); };
            require(SetTimer(nullptr, 0, 30, closeChild) != 0, "schedule modal check");
            require(view.showDialog(std::move(child)) == 7 && owned && IsWindowEnabled(root), "owned modal returns its result");
        } catch (...) { failure = std::current_exception(); }
        view.close();
    };
    require(SetTimer(nullptr, 0, 50, start) != 0, "schedule catalogue checks");
    require(run(std::move(form)) == 0 && ran, "run catalogue form");
    if (failure) std::rethrow_exception(failure);
}

void checkTreeUpdates() {
    std::vector<TreeNode> rows{{-1,L"Branch",{},{},10},{0,L"Inner",{},{},11},{1,L"Leaf",{},{},12},
                               {-1,L"Second",{},{},20},{3,L"Nested",{},{},21}};
    for (int i = 0; i < 90; ++i) rows.push_back({-1,L"Row "+std::to_wstring(i),{},{},100+i});
    rows.back().text.append(160,L'W'); // Enable horizontal scrolling.
    Form form;
    form.width = 360;
    form.height = 260;
    form.title = title;
    form.content = column({treeView(tree,rows,2),button(check,L"Test",ButtonRole::accept)});
    int changes = 0;
    form.onChange = [&](FormView&,Id) { ++changes; };
    std::exception_ptr failure;
    bool ran = false;
    form.onAction = [&](FormView& view,Id) {
        ran = true;
        try {
            HWND dialog = FindWindowW(L"#32770",title);
            view.focus(tree);
            HWND tv = GetFocus();
            auto textOf = [&](HTREEITEM handle) {
                wchar_t text[64]{};
                TVITEMW item{};
                item.mask = TVIF_TEXT;
                item.hItem = handle;
                item.pszText = text;
                item.cchTextMax = 64;
                require(TreeView_GetItem(tv,&item), "read visible tree item");
                return std::wstring(text);
            };
            const auto open = [&](HTREEITEM h) { return TreeView_GetItemState(tv,h,TVIS_EXPANDED) & TVIS_EXPANDED; };
            require(view.selectedTreeId(tree) == 12, "initial index resolves to a stable ID");
            auto branch = TreeView_GetRoot(tv);
            TreeView_Expand(tv,TreeView_GetNextSibling(tv,branch),TVE_EXPAND);
            require(view.setSelectedTreeId(tree,152), "select by stable ID");
            TreeView_Expand(tv,branch,TVE_COLLAPSE); // Remember the hidden Inner expansion.
            TreeView_SelectSetFirstVisible(tv,TreeView_GetSelection(tv));
            const auto anchor = textOf(TreeView_GetFirstVisible(tv));
            require(anchor == L"Row 52", "place a nonzero scroll anchor");
            SendMessageW(tv,WM_HSCROLL,SB_LINERIGHT,0);
            const int horizontal = GetScrollPos(tv,SB_HORZ);
            require(horizontal > 0, "scroll horizontally before update");
            rows.insert(rows.begin(),{-1,L"Inserted",{},{},999});
            for (auto& row : rows) if (row.parent >= 0) ++row.parent;
            require(view.setTreeNodes(tree,rows), "insert before the selected row");
            drain(dialog);
            require(changes == 0, "insert does not emit a change");
            require(view.selectedTreeId(tree) == 152 && view.selectedIndex(tree) == 58, "insert preserves selected ID");
            require(textOf(TreeView_GetFirstVisible(tv)) == anchor, "insert preserves the top row");
            require(GetScrollPos(tv,SB_HORZ) == horizontal, "insert preserves horizontal scroll");
            branch = TreeView_GetNextSibling(tv,TreeView_GetRoot(tv));
            require(!open(branch) && open(TreeView_GetNextSibling(tv,branch)), "independent collapsed and expanded branches survive");
            TreeView_Expand(tv,branch,TVE_EXPAND);
            require(open(TreeView_GetChild(tv,branch)), "an expansion below a collapsed branch survives");
            const auto selectedHandle = TreeView_GetSelection(tv);
            rows[58].text = L"Renamed";
            require(view.setTreeNodes(tree,rows) && TreeView_GetSelection(tv) == selectedHandle &&
                    textOf(selectedHandle) == L"Renamed", "rename in place");
            auto bad = rows;
            bad.back().id = 10;
            require(!view.setTreeNodes(tree,bad), "reject duplicate keys");
            bad.back().id = 0;
            require(!view.setTreeNodes(tree,bad), "reject missing keys");
            bad.back().id = 2000;
            bad.back().parent = static_cast<int>(bad.size());
            require(!view.setTreeNodes(tree,bad) && !view.setSelectedTreeId(tree,9999) &&
                    view.selectedTreeId(tree) == 152 && TreeView_GetSelection(tv) == selectedHandle, "invalid input is atomic");
            TreeView_SelectSetFirstVisible(tv,selectedHandle);
            rows.erase(rows.begin()+58);
            require(view.setTreeNodes(tree,rows) && view.selectedTreeId(tree) == 0 &&
                    textOf(TreeView_GetFirstVisible(tv)) == L"Row 53", "surviving neighbour anchors scroll after deletion");
            require(view.setSelectedTreeId(tree,12), "select nested leaf by ID");
            rows.erase(rows.begin()+3);
            --rows[4].parent;
            require(view.setTreeNodes(tree,rows) && view.selectedTreeId(tree) == 11, "deleting selection selects its surviving parent");
            require(view.setTreeNodes(tree,{}) && !view.selectedTreeId(tree) && !TreeView_GetCount(tv), "empty the tree");
            require(view.setTreeNodes(tree,rows) && view.setSelectedTreeId(tree,10) && view.setSelectedTreeId(tree,0) &&
                    !view.selectedTreeId(tree), "repopulate the same tree and clear its selection");
            drain(dialog);
            require(changes == 0, "programmatic edits do not emit user changes");
        } catch (...) { failure = std::current_exception(); }
        view.close();
    };
    require(SetTimer(nullptr,0,50,start) != 0, "schedule tree checks");
    require(run(std::move(form)) == 0 && ran, "run updatable tree form");
    if (failure) std::rethrow_exception(failure);
}
}

int main() { return win32test::onDesktop([](std::wstring&) { checkCatalogue(); checkTreeUpdates(); }); }
