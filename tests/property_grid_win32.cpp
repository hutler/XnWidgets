#include "win32_demo.hpp"
#include <commctrl.h>
#include <colordlg.h>
#include <filesystem>

namespace {
using namespace win32test;
std::wstring value(HWND field) {
    wchar_t text[160]{};
    SendMessageW(field, WM_GETTEXT, 160, reinterpret_cast<LPARAM>(text));
    return text;
}

void check(const wchar_t* exe, std::wstring& desktop) {
    DemoProcess demo;
    demo.start(exe, desktop);
    HWND form = demo.window(L"#32770");
    HWND tabs = FindWindowExW(form, nullptr, WC_TABCONTROLW, nullptr);
    SendMessageW(tabs, WM_KEYDOWN, VK_RIGHT, 0);
    SendMessageW(tabs, WM_KEYDOWN, VK_RIGHT, 0);
    HWND page = FindWindowExW(form, nullptr, L"XnWidgets.TabPage", L"Свойства");
    HWND area = FindWindowExW(page, nullptr, L"XnWidgets.ScrollArea", nullptr);
    HWND choice = FindWindowExW(area, nullptr, L"ComboBox", nullptr);
    HWND general = FindWindowExW(area, nullptr, L"XnWidgets.TabPage", L"Основные");
    HWND appearance = FindWindowExW(area, nullptr, L"XnWidgets.TabPage", L"Оформление");
    HWND name = FindWindowExW(general, nullptr, L"Edit", nullptr);
    HWND scale = FindWindowExW(general, name, L"Edit", nullptr);
    HWND visible = FindWindowExW(appearance, nullptr, L"Button", L"Показывать объект");
    HWND color = FindWindowExW(appearance, visible, L"Button", nullptr);
    require(choice && scale && visible && color && IsWindowVisible(name), "visible named property editors");
    require(value(name) == L"Платформа" && value(color).find(L"#428BCA") != std::wstring::npos,
            "first object loaded");
    require(bounds(name).left == bounds(scale).left && bounds(scale).left == bounds(color).left,
            "editor columns align across groups");
    SendMessageW(name, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"Мост"));
    SendMessageW(scale, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"3,5"));
    SendMessageW(visible, BM_CLICK, 0, 0);
    HWND section = FindWindowExW(area, nullptr, L"Button", L"Основные");
    SendMessageW(section, BM_CLICK, 0, 0);
    require(!IsWindowVisible(name) && IsWindowVisible(color), "collapsing one category preserves the other");
    SendMessageW(section, BM_CLICK, 0, 0);
    require(IsWindowVisible(name) && value(name) == L"Мост", "category preserves edited fields");
    SendMessageW(choice, WM_KEYDOWN, VK_END, 0);
    require(value(name) == L"Источник света" && value(scale) == L"2" &&
            value(color).find(L"#FFC857") != std::wstring::npos, "second object loaded");
    SendMessageW(choice, WM_KEYDOWN, VK_HOME, 0);
    require(value(name) == L"Мост" && value(scale) == L"3.5" &&
            SendMessageW(visible, BM_GETCHECK, 0, 0) == BST_UNCHECKED, "first object's edits retained");
    SendMessageW(form, WM_CLOSE, 0, 0);
}

void clickLogical(HWND host, int x, int y) {
    UINT dpi = GetDpiForWindow(host);
    LPARAM point = MAKELPARAM(MulDiv(x, dpi, 96), MulDiv(y, dpi, 96));
    SendMessageW(host, WM_LBUTTONDOWN, MK_LBUTTON, point);
    SendMessageW(host, WM_LBUTTONUP, 0, point);
}

void changeColor(HWND owner, HWND button) {
    PostMessageW(button, BM_CLICK, 0, 0);
    HWND chooser = nullptr;
    for (int i = 0; i < 100; ++i) {
        chooser = GetLastActivePopup(owner);
        if (chooser != owner && IsWindowVisible(chooser) && GetDlgItem(chooser, COLOR_RED)) break;
        Sleep(15);
    }
    require(chooser != owner && GetDlgItem(chooser, COLOR_RED), "color chooser owned by inspector host");
    auto replace = [&](int id, const wchar_t* digits) {
        HWND edit = GetDlgItem(chooser, id);
        SendMessageW(chooser, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(edit), TRUE);
        SendMessageW(edit, EM_SETSEL, 0, -1);
        for (auto p = digits; *p; ++p) SendMessageW(edit, WM_CHAR, *p, 1);
    };
    replace(COLOR_RED, L"233");
    replace(COLOR_GREEN, L"55");
    replace(COLOR_BLUE, L"162");
    SendMessageW(GetDlgItem(chooser, IDOK), BM_CLICK, 0, 0);
    for (int i = 0; i < 100 && value(button).find(L"#E937A2") == std::wstring::npos; ++i) Sleep(10);
    require(value(button).find(L"#E937A2") != std::wstring::npos, "confirmed color reaches property grid");
}

// Sample a point just beyond the unscaled start marker and inside its double-size shape.
COLORREF markerEdge(HWND scene) {
    RECT r{};
    GetClientRect(scene, &r);
    const UINT dpi = GetDpiForWindow(scene);
    int x = MulDiv(MulDiv(r.right, 96, dpi) / 2 - 60, dpi, 96);
    int y = MulDiv(34 + (MulDiv(r.bottom, 96, dpi) - 60) / 2 - 12, dpi, 96);
    HDC screen = GetDC(scene), dc = CreateCompatibleDC(screen);
    HBITMAP image = CreateCompatibleBitmap(screen, r.right, r.bottom);
    auto old = SelectObject(dc, image);
    BOOL painted = PrintWindow(scene, dc, PW_CLIENTONLY);
    COLORREF sample = GetPixel(dc, x, y);
    SelectObject(dc, old);
    DeleteObject(image);
    DeleteDC(dc);
    ReleaseDC(scene, screen);
    require(painted && sample != CLR_INVALID, "sample rendered scene");
    return sample;
}

void checkInspector(const wchar_t* exe, std::wstring& desktop) {
    DemoProcess demo;
    demo.start(exe, desktop);
    const wchar_t* workspace = L"XnWidgets.Workspace";
    HWND main = demo.window(workspace, L"Сцена — XnWidgets");
    HWND tool = demo.window(workspace, L"Инспектор — XnWidgets");
    HWND form = FindWindowExW(tool, nullptr, L"#32770", L"Свойства объекта");
    HWND area = FindWindowExW(form, nullptr, L"XnWidgets.ScrollArea", nullptr);
    HWND general = FindWindowExW(area, nullptr, L"XnWidgets.TabPage", L"Основные");
    HWND appearance = FindWindowExW(area, nullptr, L"XnWidgets.TabPage", L"Оформление");
    HWND name = FindWindowExW(general, nullptr, L"Edit", nullptr);
    HWND scale = FindWindowExW(general, name, L"Edit", nullptr);
    HWND visible = FindWindowExW(appearance, nullptr, L"Button", L"Показывать объект");
    HWND color = FindWindowExW(appearance, visible, L"Button", nullptr);
    require(form && name && scale && visible && color && value(name) == L"Платформа", "initial docked object");
    clickLogical(main, 145, 12); // Hierarchy tab
    HWND hierarchy = FindWindowExW(main,nullptr,L"#32770",L"Объекты сцены");
    HWND tree = FindWindowExW(hierarchy,nullptr,WC_TREEVIEWW,nullptr);
    int checkName=0;
    auto waitName = [&](const wchar_t* expected) {
        ++checkName;
        for (int i = 0; i < 100 && value(name) != expected; ++i) Sleep(10);
        if (value(name)!=expected) std::fprintf(stderr,"inspector check %d: expected length %zu, actual %zu\n",
                                               checkName,wcslen(expected),value(name).size());
        require(value(name) == expected, "inspector shows the selected tree item");
    };
    auto selectObject = [&](int index, const wchar_t* expected) {
        auto row = TreeView_GetChild(tree,TreeView_GetRoot(tree));
        for (int i = 0; row && i < index; ++i) row = TreeView_GetNextSibling(tree,row);
        require(row && TreeView_SelectItem(tree,row), "select object in the hierarchy tree");
        waitName(expected);
    };
    selectObject(1,L"Точка старта");
    require(value(name) == L"Точка старта", "hierarchy selection loads the inspector");
    SendMessageW(name, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"Старт А"));
    SendMessageW(scale, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"2"));
    changeColor(tool, color);
    selectObject(2,L"Источник света");
    require(value(name) == L"Источник света" && value(scale) == L"1", "other object retains own values");
    selectObject(1,L"Старт А");
    require(value(name) == L"Старт А" && value(scale) == L"2" &&
            value(color).find(L"#E937A2") != std::wstring::npos, "selected object's edits retained");
    clickLogical(main, 35, 12); // Scene tab
    const COLORREF chosen = RGB(0xe9, 0x37, 0xa2);
    require(markerEdge(main) == chosen, "new scale and color are rendered in the scene");
    SendMessageW(visible, BM_CLICK, 0, 0);
    require(markerEdge(main) != chosen, "hidden object disappears from scene");
    SendMessageW(visible, BM_CLICK, 0, 0);
    SendMessageW(scale, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"-"));
    require(markerEdge(main) == chosen, "incomplete input preserves last valid scale");

    // Drop the hierarchy over the embedded controls, then select an object while the grid is hidden.
    RECT client{};
    GetClientRect(tool, &client);
    POINT center{client.right / 2, client.bottom / 2};
    ClientToScreen(tool, &center);
    require(IsChild(form, WindowFromPoint(center)), "drop target lies over the live editor");
    ScreenToClient(main, &center);
    UINT dpi = GetDpiForWindow(main);
    SendMessageW(main, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(MulDiv(145, dpi, 96), 12));
    SendMessageW(main, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(center.x, center.y));
    SendMessageW(main, WM_LBUTTONUP, 0, MAKELPARAM(center.x, center.y));
    require(demo.window(workspace, L"Иерархия — XnWidgets") == tool && !IsWindowVisible(form),
            "hierarchy docks over editor and hides inactive inspector");
    selectObject(0,L"Платформа");
    clickLogical(tool, 35, 12);
    require(IsWindowVisible(name) && value(name) == L"Платформа" && value(scale) == L"1",
            "reactivated inspector shows current selection");

    SendMessageW(scale, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"1,"));
    HWND fold = FindWindowExW(area, nullptr, L"Button", L"Оформление");
    SendMessageW(fold, BM_CLICK, 0, 0);
    GetClientRect(main, &client);
    POINT edge{client.right - 5, client.bottom / 2};
    ClientToScreen(main, &edge);
    ScreenToClient(tool, &edge);
    SendMessageW(tool, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(12, 12));
    SendMessageW(tool, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(edge.x, edge.y));
    SendMessageW(tool, WM_LBUTTONUP, 0, MAKELPARAM(edge.x, edge.y));
    require(demo.window(workspace, L"Сцена + Инспектор — XnWidgets") == main && GetParent(form) == main &&
            IsWindowVisible(scale) && value(scale) == L"1," && !IsWindowVisible(color),
            "reparent preserves the numeric draft and collapsed category");
    selectObject(1,L"Старт А");
    require(value(name) == L"Старт А", "hierarchy on another host updates the split inspector");
    SendMessageW(name, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"После стыковки"));
    selectObject(0,L"Платформа");
    selectObject(1,L"После стыковки");
    require(value(name) == L"После стыковки", "edits from reparented controls reach the selected object");

    HWND add = FindWindowExW(hierarchy,nullptr,L"Button",L"Добавить");
    HWND rename = FindWindowExW(hierarchy,nullptr,L"Button",L"Переименовать");
    HWND remove = FindWindowExW(hierarchy,nullptr,L"Button",L"Удалить");
    require(add && rename && remove, "hierarchy editing actions are mounted");
    SendMessageW(add,BM_CLICK,0,0);
    require(value(name) == L"После стыковки", "adding keeps the parent selected");
    auto parent = TreeView_GetSelection(tree);
    require(TreeView_Expand(tree,parent,TVE_EXPAND), "open the newly populated branch");
    const auto child = TreeView_GetChild(tree,parent);
    require(child && TreeView_SelectItem(tree,child), "select new object");
    waitName(L"Объект 1");
    SendMessageW(tree,WM_KEYDOWN,VK_F2,0);
    HWND draft=FindWindowExW(tree,nullptr,L"Edit",nullptr);
    require(draft && value(draft)==L"Объект 1","F2 edits the tree row");
    SendMessageW(draft,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"отменить"));
    SendMessageW(draft,WM_KEYDOWN,VK_ESCAPE,0);
    require(!IsWindow(draft) && value(name)==L"Объект 1","Escape cancels rename");
    SendMessageW(rename,BM_CLICK,0,0);
    draft=FindWindowExW(tree,nullptr,L"Edit",nullptr);
    require(draft!=nullptr,"rename button opens an inline editor");
    SendMessageW(draft,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"   "));
    SendMessageW(draft,WM_KEYDOWN,VK_RETURN,0);
    require(IsWindowVisible(draft) && value(draft)==L"   " && value(name)==L"Объект 1","invalid draft kept");
    SendMessageW(draft,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"Вложенный"));
    SendMessageW(draft,WM_KEYDOWN,VK_RETURN,0);
    waitName(L"Вложенный");
    require(TreeView_GetSelection(tree) == child, "renaming keeps the native selection");
    SendMessageW(remove,BM_CLICK,0,0);
    waitName(L"После стыковки");
    require(!TreeView_GetChild(tree,TreeView_GetSelection(tree)), "deleting the last child restores its parent");

    const int line=TreeView_GetItemHeight(tree);
    auto point=[&](int row){return MAKELPARAM(MulDiv(104,GetDpiForWindow(tree),96),line*row+line/2);};
    auto click=[&](int row,WPARAM mods) {
        SendMessageW(tree,WM_LBUTTONDOWN,MK_LBUTTON|mods,point(row));
        SendMessageW(tree,WM_LBUTTONUP,mods,point(row));
    };
    auto drag=[&](int from,int to,bool cancel) {
        SendMessageW(tree,WM_LBUTTONDOWN,MK_LBUTTON,point(from));
        SendMessageW(tree,WM_MOUSEMOVE,MK_LBUTTON,point(to));
        if (cancel) SendMessageW(tree,WM_KEYDOWN,VK_ESCAPE,0);
        SendMessageW(tree,WM_LBUTTONUP,0,point(to));
    };
    auto root=TreeView_GetRoot(tree);
    click(1,MK_CONTROL);
    require(!IsWindowEnabled(rename) && !IsWindowEnabled(add),"Ctrl selects two objects");
    drag(1,4,true);
    drag(1,0,false); // Same parent. Application vetoes this drop.
    require(TreeView_GetRoot(tree)==root && !IsWindowEnabled(rename),"cancel and veto keep the original tree and selection");
    drag(1,4,false);
    root=TreeView_GetRoot(tree);
    const auto light=TreeView_GetChild(tree,root);
    const auto destination=TreeView_GetNextSibling(tree,light);
    const auto first=TreeView_GetChild(tree,destination);
    const auto second=TreeView_GetNextSibling(tree,first);
    require(destination && !TreeView_GetNextSibling(tree,destination) && first && second &&
            TreeView_GetNextSibling(tree,second) && TreeView_GetSelection(tree)==first &&
            !IsWindowEnabled(rename),"move both selected objects to Environment and keep selection");
    click(3,0);
    waitName(L"Платформа");
    click(4,0);
    waitName(L"После стыковки");
    click(3,MK_SHIFT);
    drag(4,0,false);
    require(!IsWindowEnabled(rename) && TreeView_GetSelection(tree)==TreeView_GetChild(tree,TreeView_GetRoot(tree)),
            "Shift range moves back under the scene");
    selectObject(1,L"После стыковки");
}

void checkWalkthrough(const wchar_t* exe, std::wstring& desktop) {
    struct Profile {
        std::filesystem::path root = std::filesystem::temp_directory_path() /
            (L"XnInspector-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
        Profile() {
            require(std::filesystem::create_directory(root), "create private inspector profile");
            require(SetEnvironmentVariableW(L"LOCALAPPDATA", root.c_str()), "use the private profile for both launches");
        }
        ~Profile() {
            auto directory = root / L"XnWidgets" / L"ObjectInspector";
            std::error_code ec;
            for (auto path : {directory / L"view.ini", directory / L"objects.ini", directory / L"layout.xndock",
                              directory, directory.parent_path(), root})
                std::filesystem::remove(path, ec);
        }
    } profile;
    DemoProcess demo;
    demo.start(exe, desktop);
    const wchar_t* host = L"XnWidgets.Workspace";
    HWND objects = demo.window(host, L"Objects — Object Inspector");
    HWND inspector = demo.window(host, L"Inspector — Object Inspector");
    HWND hierarchy = FindWindowExW(objects, nullptr, L"#32770", nullptr);
    HWND fields = FindWindowExW(inspector, nullptr, L"#32770", nullptr);
    HWND tree = FindWindowExW(hierarchy, nullptr, WC_TREEVIEWW, nullptr);
    auto category=[](HWND form,const wchar_t* title) {
        auto body=FindWindowExW(form,nullptr,L"XnWidgets.ScrollArea",nullptr);
        return FindWindowExW(body,nullptr,L"XnWidgets.TabPage",title);
    };
    HWND body=FindWindowExW(fields,nullptr,L"XnWidgets.ScrollArea",nullptr);
    HWND name = FindWindowExW(category(fields,L"Identity"), nullptr, L"Edit", nullptr);
    HWND display=category(fields,L"Display");
    HWND visible = FindWindowExW(display, nullptr, L"Button", L"Show object");
    HWND layer=FindWindowExW(display,nullptr,L"ComboBox",nullptr);
    HWND fold=FindWindowExW(body,nullptr,L"Button",L"Display");
    // Tree selection is posted to the form. Wait for a later message to the same UI thread.
    auto flushEdits = [&] {
        const auto modified = SendMessageW(name,EM_GETMODIFY,0,0) != 0;
        require(PostMessageW(name,EM_SETMODIFY,!modified,0), "queue UI barrier");
        for (int attempt = 0; attempt < 200; ++attempt) {
            if ((SendMessageW(name,EM_GETMODIFY,0,0) != 0) != modified) {
                SendMessageW(name,EM_SETMODIFY,modified,0);
                return;
            }
            Sleep(5);
        }
        throw std::runtime_error("inspector did not drain its selection events");
    };
    auto selectRow = [&](HTREEITEM item) {
        const bool ok = TreeView_SelectItem(tree,item) != FALSE;
        flushEdits();
        return ok;
    };
    flushEdits();
    auto root = TreeView_GetRoot(tree);
    auto camera = TreeView_GetChild(tree, root);
    auto light = TreeView_GetNextSibling(tree, camera);
    require(root && camera && light && name && visible, "walkthrough controls mounted");
    require(TreeView_GetSelection(tree) == camera && value(name) == L"Camera", "initial camera selection");
    auto historyButton = [](HWND form, const wchar_t* caption) {
        return FindWindowExW(FindWindowExW(form,nullptr,TOOLBARCLASSNAMEW,nullptr),nullptr,L"Button",caption);
    };
    const HWND undo = historyButton(hierarchy,L"Undo"), redo = historyButton(fields,L"Redo");
    HWND choose=FindWindowExW(body,nullptr,L"Button",L"Group...");
    HWND single=FindWindowExW(body,nullptr,L"Button",L"Single");
    HWND applyName=FindWindowExW(body,nullptr,L"Button",L"Apply name");
    require(choose && single && applyName && PostMessageW(choose,BM_CLICK,0,0),"open group picker");
    HWND picker=demo.window(L"#32770",L"Choose objects");
    HWND area=FindWindowExW(picker,nullptr,L"XnWidgets.ScrollArea",nullptr);
    HWND accept=FindWindowExW(picker,nullptr,L"Button",L"Edit group");
    require(area && accept && !IsWindowEnabled(accept),"group requires two objects");
    for (auto caption : {L"70   Key light",L"100   Set dressing"}) {
        HWND member=FindWindowExW(area,nullptr,L"Button",caption);
        require(member!=nullptr,"stable ID in group picker");
        SendMessageW(member,BM_CLICK,0,0);
    }
    require(IsWindowEnabled(accept),"edit selected group");
    SendMessageW(accept,BM_CLICK,0,0);
    flushEdits();
    auto flag=[&]{ return SendMessageW(visible,BM_GETCHECK,0,0); };
    require(flag()==BST_INDETERMINATE && value(name).empty() && !IsWindowEnabled(applyName) &&
            !IsWindowEnabled(undo),"mixed selection does not write");
    auto currentLayer=[&]{return SendMessageW(layer,CB_GETCURSEL,0,0);};
    require(layer && fold && currentLayer()==CB_ERR,"mixed layer has no selection");
    SendMessageW(fold,BM_CLICK,0,0);
    require(!IsWindowVisible(layer) && IsWindowVisible(name),"collapse just Display");
    SendMessageW(fold,BM_CLICK,0,0);
    require(IsWindowVisible(layer) && !IsWindowEnabled(undo) && currentLayer()==CB_ERR,
            "expanding a mixed layer never writes");
    SendMessageW(layer,WM_KEYDOWN,VK_END,0);
    require(currentLayer()==3 && IsWindowEnabled(undo),"apply Overlay to three objects");
    // Post a real shortcut through the workspace loop on the private test desktop.
    const auto target=GetWindowThreadProcessId(layer,nullptr);
    require(AttachThreadInput(GetCurrentThreadId(),target,TRUE),"share inspector input state");
    BYTE keys[256]{};
    keys[VK_CONTROL]=keys[VK_LCONTROL]=0x80;
    require(SetKeyboardState(keys) && PostMessageW(layer,WM_KEYDOWN,'Z',1),"send Ctrl+Z to layer");
    flushEdits();
    keys[VK_CONTROL]=keys[VK_LCONTROL]=0;
    require(SetKeyboardState(keys) && AttachThreadInput(GetCurrentThreadId(),target,FALSE),"release test Ctrl");
    require(currentLayer()==CB_ERR && !IsWindowEnabled(undo) && IsWindowEnabled(redo),
            "one Ctrl+Z restores mixed layers and empties the history");
    SendMessageW(redo,BM_CLICK,0,0);
    require(currentLayer()==3,"redo layer batch");
    SendMessageW(undo,BM_CLICK,0,0);
    SendMessageW(visible,WM_KEYDOWN,VK_SPACE,1);
    SendMessageW(visible,WM_KEYUP,VK_SPACE,1);
    require(flag()==BST_CHECKED && IsWindowEnabled(undo),"Space resolves a mixed value to checked");
    SendMessageW(undo,BM_CLICK,0,0);
    require(flag()==BST_INDETERMINATE && !IsWindowEnabled(undo),"one Undo restores different flags");
    SendMessageW(visible,BM_CLICK,0,0);
    require(flag()==BST_CHECKED,"click resolves mixed to checked");
    SendMessageW(visible,BM_CLICK,0,0);
    require(flag()==BST_UNCHECKED,"second click clears the group");
    SendMessageW(undo,BM_CLICK,0,0);
    SendMessageW(undo,BM_CLICK,0,0);
    SendMessageW(redo,BM_CLICK,0,0);
    require(flag()==BST_CHECKED,"redo group visibility");
    SendMessageW(undo,BM_CLICK,0,0);
    SendMessageW(name,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"   "));
    SendMessageW(applyName,BM_CLICK,0,0);
    require(value(name)==L"   " && IsWindowEnabled(applyName) && !IsWindowEnabled(undo) &&
            FindWindowExW(body,nullptr,L"Static",L"Enter a shared name."),"invalid draft and message survive rejection");
    SendMessageW(name,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"Draft"));
    require(IsWindowEnabled(applyName) && !IsWindowEnabled(undo),"explicit group name commit required");
    SendMessageW(single,BM_CLICK,0,0);
    require(flag()==BST_CHECKED && value(name)==L"Camera" && currentLayer()==0 && !IsWindowEnabled(applyName),"discard draft on selection change");
    require(selectRow(light) && value(name) == L"Key light" && currentLayer()==1 &&
            SendMessageW(visible, BM_GETCHECK, 0, 0) == BST_UNCHECKED, "light has its own fields");
    SendMessageW(layer,WM_KEYDOWN,VK_END,0);
    require(currentLayer()==3,"change the light's own layer");
    SendMessageW(name, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"Rim light"));
    SendMessageW(visible, BM_CLICK, 0, 0);
    require(TreeView_GetSelection(tree) == light, "rename keeps the same selected tree item");
    require(selectRow(root) && value(name).empty() && !IsWindowEnabled(name) &&
            !IsWindowEnabled(visible), "scene folder clears and disables the inspector");
    SendMessageW(tree, WM_CHAR, L'R', 0);
    flushEdits();
    require(TreeView_GetSelection(tree) == light && value(name) == L"Rim light" &&
            IsWindowEnabled(visible) && SendMessageW(visible, BM_GETCHECK, 0, 0) == BST_CHECKED,
            "tree finds renamed light and inspector restores its edits");

    RECT client{};
    GetClientRect(objects, &client);
    POINT right{client.right - 5, client.bottom / 2};
    MapWindowPoints(objects, inspector, &right, 1);
    SendMessageW(inspector, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(12, 12));
    SendMessageW(inspector, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(right.x, right.y));
    SendMessageW(inspector, WM_LBUTTONUP, 0, MAKELPARAM(right.x, right.y));
    require(GetParent(fields) == objects && IsWindowVisible(name), "inspector docks beside the tree");
    require(selectRow(camera) && value(name) == L"Camera", "docked inspector follows selection");
    SendMessageW(name, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"Orbit camera"));
    require(selectRow(light) && value(name) == L"Rim light" &&
            selectRow(camera) && value(name) == L"Orbit camera", "writes reach model after docking");

    POINT tab{bounds(fields).left, 0};
    ScreenToClient(objects, &tab);
    int inset = MulDiv(12, GetDpiForWindow(objects), 96);
    SendMessageW(objects, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(tab.x + inset, inset));
    HWND floating = demo.window(host, L"Inspector — Object Inspector");
    require(GetParent(fields) == floating && selectRow(light) &&
            value(name) == L"Rim light", "floating inspector still follows the tree");
    require(undo && redo && IsWindowEnabled(undo) && !IsWindowEnabled(redo), "shared history in both panels");
    SendMessageW(undo,BM_CLICK,0,0);
    require(value(name) == L"Rim light" && selectRow(camera) && value(name) == L"Camera",
            "undo in the hierarchy targets the edited camera while the light is selected");
    SendMessageW(redo,BM_CLICK,0,0);
    require(value(name) == L"Orbit camera" && !IsWindowEnabled(redo), "redo in floating inspector reloads the model");

    MONITORINFO monitor{sizeof(monitor)};
    require(GetMonitorInfoW(MonitorFromWindow(floating, MONITOR_DEFAULTTONEAREST), &monitor), "read inspector work area");
    require(SetWindowPos(floating, nullptr, monitor.rcWork.left + 35, monitor.rcWork.top + 52,
                         410, 315, SWP_NOZORDER | SWP_NOACTIVATE), "place detached inspector");
    const RECT expected = bounds(floating);
    const wchar_t* renamed = L"  Камера \"А\" \U0001F4F7  ";
    require(selectRow(camera), "select camera before saving");
    SendMessageW(name, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(renamed));
    SendMessageW(visible, BM_CLICK, 0, 0);
    require(selectRow(light), "leave renamed light selected at shutdown");
    require(SetWindowPos(objects,nullptr,monitor.rcWork.left + 5,monitor.rcWork.top + 10,430,330,
                         SWP_NOZORDER | SWP_NOACTIVATE), "give tree a scrollable viewport");
    auto set = TreeView_GetNextSibling(tree,light);
    require(set && TreeView_Expand(tree,set,TVE_EXPAND), "open set dressing");
    auto foreground = TreeView_GetChild(tree,set);
    auto background = TreeView_GetNextSibling(tree,foreground);
    require(foreground && background && TreeView_Expand(tree,foreground,TVE_EXPAND), "open foreground branch");
    auto prop = [&](HTREEITEM group,int number) {
        auto item = TreeView_GetChild(tree,group);
        for (int i = 1; item && i < number; ++i) item = TreeView_GetNextSibling(tree,item);
        return item;
    };
    auto setTop = [&](HTREEITEM item) {
        require(item && TreeView_SelectSetFirstVisible(tree,item) && TreeView_GetFirstVisible(tree) == item,
                "scroll to a prop independently of selection");
    };
    require(selectRow(prop(foreground,8)), "select a row for horizontal scroll coverage");
    const std::wstring wideName(160,L'W');
    SendMessageW(name,WM_SETTEXT,0,reinterpret_cast<LPARAM>(wideName.c_str()));
    require(selectRow(light), "select light before searching");
    setTop(prop(foreground,20));
    SendMessageW(tree,WM_HSCROLL,SB_LINERIGHT,0);
    const int horizontal = GetScrollPos(tree,SB_HORZ);
    require(horizontal > 0, "tree starts horizontally scrolled");
    HWND search = FindWindowExW(hierarchy,nullptr,L"Edit",nullptr);
    HWND clear = FindWindowExW(hierarchy,nullptr,L"Button",L"Clear");
    require(search && clear && !IsWindowEnabled(clear), "empty search has a disabled Clear button");
    auto typeSearch = [&](const wchar_t* text) {
        SendMessageW(search,WM_SETTEXT,0,reinterpret_cast<LPARAM>(text));
    };
    auto searchFocused=[&] {
        GUITHREADINFO info{sizeof(GUITHREADINFO)};
        return GetGUIThreadInfo(GetWindowThreadProcessId(search,nullptr),&info) && info.hwndFocus==search;
    };
    const auto fullTreeCount=TreeView_GetCount(tree);
    typeSearch(L"Camera");
    require(TreeView_GetCount(tree)==0 && !IsWindowEnabled(name),"start Escape check on an empty result");
    SendMessageW(hierarchy,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(search),TRUE);
    require(searchFocused(),"search receives focus after native shortcut test");
    require((SendMessageW(search,WM_GETDLGCODE,VK_ESCAPE,0)&DLGC_WANTMESSAGE)!=0,
            "focused search claims Escape while there is text");
    SendMessageW(search,WM_KEYDOWN,VK_ESCAPE,1);
    require(value(search).empty() && !IsWindowEnabled(clear),"Escape clears filter and disables Clear");
    require(searchFocused(),"Escape keeps focus in search");
    require(value(name)==L"Rim light","Escape restores selection");
    require(TreeView_GetCount(tree)==fullTreeCount,"Escape restores full tree");
    require(!(SendMessageW(search,WM_GETDLGCODE,VK_ESCAPE,0)&DLGC_WANTMESSAGE),"empty field yields Escape");
    typeSearch(L"rOp 27");
    root = TreeView_GetRoot(tree);
    set = TreeView_GetChild(tree,root);
    foreground = TreeView_GetChild(tree,set);
    background = TreeView_GetNextSibling(tree,foreground);
    const auto secondMatch = TreeView_GetChild(tree,background);
    require(TreeView_GetCount(tree) == 6 && secondMatch && value(name) == L"Prop 27" &&
            selectRow(secondMatch), "substring search reveals both paths, including the collapsed branch");
    SendMessageW(name,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"Дет"));
    SendMessageW(name,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"Деталь B"));
    typeSearch(L"еТаЛ");
    require(TreeView_GetCount(tree) == 4 && value(name) == L"Деталь B",
            "Unicode search finds the renamed object by its new name");
    typeSearch(L"Prop 27");
    require(TreeView_GetCount(tree) == 4 && value(name) == L"Prop 27",
            "editing the second result leaves its identically named sibling intact");
    typeSearch(L"missing object");
    require(!TreeView_GetRoot(tree) && value(name).empty() && !IsWindowEnabled(name) && IsWindowEnabled(clear),
            "no matches clears the inspector");
    SendMessageW(clear,BM_CLICK,0,0);
    root = TreeView_GetRoot(tree);
    camera = TreeView_GetChild(tree,root);
    light = TreeView_GetNextSibling(tree,camera);
    set = TreeView_GetNextSibling(tree,light);
    foreground = TreeView_GetChild(tree,set);
    background = TreeView_GetNextSibling(tree,foreground);
    require(value(search).empty() && searchFocused() && !IsWindowEnabled(clear) && TreeView_GetSelection(tree) == light &&
            value(name) == L"Rim light" && TreeView_GetFirstVisible(tree) == prop(foreground,20) &&
            std::abs(GetScrollPos(tree,SB_HORZ) - horizontal) <= 1 &&
            !(TreeView_GetItemState(tree,background,TVIS_EXPANDED) & TVIS_EXPANDED),
            "Clear restores original branches, both scroll axes, selection and inspector");
    typeSearch(L"еТаЛ");
    require(value(name) == L"Деталь B", "leave a filtered result selected at shutdown");
    auto closeSession = [&](DemoProcess& session) {
        SendMessageW(objects, WM_CLOSE, 0, 0);
        DWORD code;
        require(WaitForSingleObject(session.process, 5000) == WAIT_OBJECT_0 && GetExitCodeProcess(session.process, &code) &&
                code == 0, "main window saves and ends inspector session");
    };
    auto reopen = [&](DemoProcess& session) {
        session.start(exe, desktop);
        objects = session.window(host, L"Objects — Object Inspector");
        floating = session.window(host, L"Inspector — Object Inspector");
        const RECT restored = bounds(floating);
        require(EqualRect(&expected, &restored), "restore detached inspector position and size");
        fields = FindWindowExW(floating, nullptr, L"#32770", nullptr);
        name = FindWindowExW(category(fields,L"Identity"), nullptr, L"Edit", nullptr);
        visible = FindWindowExW(category(fields,L"Display"), nullptr, L"Button", L"Show object");
        layer = FindWindowExW(category(fields,L"Display"),nullptr,L"ComboBox",nullptr);
        hierarchy = FindWindowExW(objects, nullptr, L"#32770", nullptr);
        tree = FindWindowExW(hierarchy, nullptr, WC_TREEVIEWW, nullptr);
        flushEdits();
        root = TreeView_GetRoot(tree);
        camera = TreeView_GetChild(tree, root);
        light = TreeView_GetNextSibling(tree, camera);
        set = TreeView_GetNextSibling(tree,light);
        foreground = TreeView_GetChild(tree,set);
        background = TreeView_GetNextSibling(tree,foreground);
        require(root && name && visible, "restored panels are mounted");
    };
    closeSession(demo);

    DemoProcess restarted;
    reopen(restarted);
    require(value(FindWindowExW(hierarchy,nullptr,L"Edit",nullptr)).empty() &&
            std::abs(GetScrollPos(tree,SB_HORZ) - horizontal) <= 1,
            "relaunch after searching starts with the normal tree and its original horizontal offset");
    require(light && TreeView_GetSelection(tree) == light && value(name) == L"Rim light" && currentLayer()==3 &&
            SendMessageW(visible, BM_GETCHECK, 0, 0) == BST_CHECKED, "first frame shows the previously selected light");
    require(foreground && background && (TreeView_GetItemState(tree,foreground,TVIS_EXPANDED) & TVIS_EXPANDED) &&
            !(TreeView_GetItemState(tree,background,TVIS_EXPANDED) & TVIS_EXPANDED) &&
            TreeView_GetFirstVisible(tree) == prop(foreground,20), "restore open and closed branches and off-selection top row");
    require(TreeView_Expand(tree,background,TVE_EXPAND), "open background without selecting a new object");
    setTop(prop(background,24));
    closeSession(restarted);

    DemoProcess scrolled;
    reopen(scrolled);
    require(TreeView_GetSelection(tree) == light && value(name) == L"Rim light" && prop(background,24) &&
            TreeView_GetFirstVisible(tree) == prop(background,24), "changes to only branches and scrolling survive restart");
    require(selectRow(camera) && value(name) == renamed &&
            SendMessageW(visible, BM_GETCHECK, 0, 0) == BST_UNCHECKED, "restore camera name, Unicode and visibility");
    require(selectRow(root), "change only selection to the Scene folder");
    require(TreeView_Expand(tree,set,TVE_COLLAPSE), "collapse ancestor of expanded groups");
    closeSession(scrolled);

    DemoProcess folderSession;
    reopen(folderSession);
    require(TreeView_GetSelection(tree) == root && value(name).empty() && !IsWindowEnabled(name) &&
            !IsWindowEnabled(visible), "selection-only session restores folder with empty disabled editors");
    require(set && !(TreeView_GetItemState(tree,set,TVIS_EXPANDED) & TVIS_EXPANDED) &&
            TreeView_Expand(tree,set,TVE_EXPAND) && prop(background,24) &&
            (TreeView_GetItemState(tree,background,TVIS_EXPANDED) & TVIS_EXPANDED),
            "reopening a collapsed ancestor reveals its remembered expanded descendants");
    require(selectRow(nullptr), "clear selection before closing");
    closeSession(folderSession);

    DemoProcess emptySession;
    reopen(emptySession);
    require(!TreeView_GetSelection(tree) && value(name).empty() && !IsWindowEnabled(name) && !IsWindowEnabled(visible),
            "an explicitly cleared selection remains empty on restart");
    closeSession(emptySession);

    const auto viewFile = profile.root / L"XnWidgets" / L"ObjectInspector" / L"view.ini";
    require(std::filesystem::remove(viewFile), "simulate a 0.12.2 profile without saved selection");
    int legacyLight = 70;
    require(WritePrivateProfileStructW(L"Tree.v1",L"SelectedId",&legacyLight,sizeof(legacyLight),viewFile.c_str()),
            "write a 0.12.3 selection-only profile");
    DemoProcess legacy;
    reopen(legacy);
    require(light && TreeView_GetSelection(tree) == light && value(name) == L"Rim light",
            "selection-only profile opens the saved object with default branch expansion");
    closeSession(legacy);
    require(std::filesystem::remove(viewFile), "reset private profile to pre-selection format");
    for (bool unknownId : {false, true}) {
        if (unknownId) {
            int missing = 9999;
            require(WritePrivateProfileStructW(L"Tree.v1", L"SelectedId", &missing, sizeof(missing), viewFile.c_str()),
                    "simulate a saved node that no longer exists");
        }
        DemoProcess fallback;
        reopen(fallback);
        require(camera && TreeView_GetSelection(tree) == camera && value(name) == renamed &&
                IsWindowEnabled(name), "missing or obsolete selection falls back to the existing camera properties");
        closeSession(fallback);
    }

    DemoProcess tabbed;
    reopen(tabbed);
    require(TreeView_Expand(tree,set,TVE_EXPAND), "open set for tabbed layout");
    foreground = TreeView_GetChild(tree,set);
    require(TreeView_Expand(tree,foreground,TVE_EXPAND), "open props for tabbed layout");
    setTop(prop(foreground,22));
    GetClientRect(objects,&client);
    POINT center{client.right / 2,client.bottom / 2};
    MapWindowPoints(objects,floating,&center,1);
    // Bring Objects above the previously moved floating inspector at the drop point.
    SetWindowPos(objects,HWND_TOP,0,0,0,0,SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SendMessageW(floating,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(12,12));
    SendMessageW(floating,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(center.x,center.y));
    SendMessageW(floating,WM_LBUTTONUP,0,MAKELPARAM(center.x,center.y));
    require(GetParent(fields) == objects && !IsWindowVisible(tree), "tree is behind the Inspector tab at shutdown");
    closeSession(tabbed);
    DemoProcess tabRestart;
    tabRestart.start(exe,desktop);
    objects = tabRestart.window(host,L"Inspector — Object Inspector");
    clickLogical(objects,20,12);
    hierarchy = FindWindowExW(objects,nullptr,L"#32770",L"Objects");
    tree = FindWindowExW(hierarchy,nullptr,WC_TREEVIEWW,nullptr);
    camera = TreeView_GetChild(tree,TreeView_GetRoot(tree));
    foreground = TreeView_GetChild(tree,TreeView_GetNextSibling(tree,TreeView_GetNextSibling(tree,camera)));
    require(IsWindowVisible(tree) && prop(foreground,22) && TreeView_GetFirstVisible(tree) == prop(foreground,22),
            "previously inactive tree opens at the saved top row");
    search = FindWindowExW(hierarchy,nullptr,L"Edit",nullptr);
    typeSearch(L"еТаЛ");
    HWND tabInspector = FindWindowExW(objects,nullptr,L"#32770",L"Inspector");
    require(TreeView_GetCount(tree) == 4 && value(FindWindowExW(category(tabInspector,L"Identity"),nullptr,L"Edit",nullptr)) == L"Деталь B",
            "rename performed inside search was saved under the correct stable ID");
    closeSession(tabRestart);
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 2 && argc != 3) return 1;
    return win32test::onDesktop([&](std::wstring& desktop) {
        if (argc == 2) check(argv[1], desktop);
        else if (std::wstring(argv[2]) == L"--walkthrough") checkWalkthrough(argv[1], desktop);
        else checkInspector(argv[1], desktop);
    });
}
