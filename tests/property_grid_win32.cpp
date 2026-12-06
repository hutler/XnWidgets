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
    auto waitName = [&](const wchar_t* expected) {
        for (int i = 0; i < 100 && value(name) != expected; ++i) Sleep(10);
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
    HWND rename = FindWindowExW(hierarchy,nullptr,L"Button",L"Переименовать…");
    HWND remove = FindWindowExW(hierarchy,nullptr,L"Button",L"Удалить");
    require(add && rename && remove, "hierarchy editing actions are mounted");
    SendMessageW(add,BM_CLICK,0,0);
    require(value(name) == L"После стыковки", "adding keeps the parent selected");
    auto parent = TreeView_GetSelection(tree);
    require(TreeView_Expand(tree,parent,TVE_EXPAND), "open the newly populated branch");
    const auto child = TreeView_GetChild(tree,parent);
    require(child && TreeView_SelectItem(tree,child), "select new object");
    waitName(L"Объект 1");
    PostMessageW(rename,BM_CLICK,0,0);
    HWND prompt = demo.window(L"#32770",L"Переименовать объект");
    SendMessageW(FindWindowExW(prompt,nullptr,L"Edit",nullptr),WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"Вложенный"));
    SendMessageW(GetDlgItem(prompt,IDOK),BM_CLICK,0,0);
    waitName(L"Вложенный");
    require(TreeView_GetSelection(tree) == child, "renaming keeps the native selection");
    SendMessageW(remove,BM_CLICK,0,0);
    waitName(L"После стыковки");
    require(!TreeView_GetChild(tree,TreeView_GetSelection(tree)), "deleting the last child restores its parent");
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
    HWND name = FindWindowExW(fields, nullptr, L"Edit", nullptr);
    HWND visible = FindWindowExW(fields, nullptr, L"Button", L"Show object");
    auto root = TreeView_GetRoot(tree);
    auto camera = TreeView_GetChild(tree, root);
    auto light = TreeView_GetNextSibling(tree, camera);
    require(root && camera && light && name && visible, "walkthrough controls mounted");
    require(TreeView_GetSelection(tree) == camera && value(name) == L"Camera", "initial camera selection");
    require(TreeView_SelectItem(tree, light) && value(name) == L"Key light" &&
            SendMessageW(visible, BM_GETCHECK, 0, 0) == BST_UNCHECKED, "light has its own fields");
    SendMessageW(name, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"Rim light"));
    SendMessageW(visible, BM_CLICK, 0, 0);
    require(TreeView_GetSelection(tree) == light, "rename keeps the same selected tree item");
    require(TreeView_SelectItem(tree, root) && value(name).empty() && !IsWindowEnabled(name) &&
            !IsWindowEnabled(visible), "scene folder clears and disables the inspector");
    SendMessageW(tree, WM_CHAR, L'R', 0);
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
    require(TreeView_SelectItem(tree, camera) && value(name) == L"Camera", "docked inspector follows selection");
    SendMessageW(name, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"Orbit camera"));
    require(TreeView_SelectItem(tree, light) && value(name) == L"Rim light" &&
            TreeView_SelectItem(tree, camera) && value(name) == L"Orbit camera", "writes reach model after docking");

    POINT tab{bounds(fields).left, 0};
    ScreenToClient(objects, &tab);
    int inset = MulDiv(12, GetDpiForWindow(objects), 96);
    SendMessageW(objects, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(tab.x + inset, inset));
    HWND floating = demo.window(host, L"Inspector — Object Inspector");
    require(GetParent(fields) == floating && TreeView_SelectItem(tree, light) &&
            value(name) == L"Rim light", "floating inspector still follows the tree");

    MONITORINFO monitor{sizeof(monitor)};
    require(GetMonitorInfoW(MonitorFromWindow(floating, MONITOR_DEFAULTTONEAREST), &monitor), "read inspector work area");
    require(SetWindowPos(floating, nullptr, monitor.rcWork.left + 35, monitor.rcWork.top + 52,
                         410, 315, SWP_NOZORDER | SWP_NOACTIVATE), "place detached inspector");
    const RECT expected = bounds(floating);
    const wchar_t* renamed = L"  Камера \"А\" \U0001F4F7  ";
    require(TreeView_SelectItem(tree, camera), "select camera before saving");
    SendMessageW(name, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(renamed));
    SendMessageW(visible, BM_CLICK, 0, 0);
    require(TreeView_SelectItem(tree, light), "leave renamed light selected at shutdown");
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
        name = FindWindowExW(fields, nullptr, L"Edit", nullptr);
        visible = FindWindowExW(fields, nullptr, L"Button", L"Show object");
        hierarchy = FindWindowExW(objects, nullptr, L"#32770", nullptr);
        tree = FindWindowExW(hierarchy, nullptr, WC_TREEVIEWW, nullptr);
        root = TreeView_GetRoot(tree);
        camera = TreeView_GetChild(tree, root);
        light = TreeView_GetNextSibling(tree, camera);
        require(root && name && visible, "restored panels are mounted");
    };
    closeSession(demo);

    DemoProcess restarted;
    reopen(restarted);
    require(light && TreeView_GetSelection(tree) == light && value(name) == L"Rim light" &&
            SendMessageW(visible, BM_GETCHECK, 0, 0) == BST_CHECKED, "first frame shows the previously selected light");
    require(TreeView_SelectItem(tree, camera) && value(name) == renamed &&
            SendMessageW(visible, BM_GETCHECK, 0, 0) == BST_UNCHECKED, "restore camera name, Unicode and visibility");
    require(TreeView_SelectItem(tree, root), "change only selection to the Scene folder");
    closeSession(restarted);

    DemoProcess folderSession;
    reopen(folderSession);
    require(TreeView_GetSelection(tree) == root && value(name).empty() && !IsWindowEnabled(name) &&
            !IsWindowEnabled(visible), "selection-only session restores folder with empty disabled editors");
    require(TreeView_SelectItem(tree, nullptr), "clear selection before closing");
    closeSession(folderSession);

    DemoProcess emptySession;
    reopen(emptySession);
    require(!TreeView_GetSelection(tree) && value(name).empty() && !IsWindowEnabled(name) && !IsWindowEnabled(visible),
            "an explicitly cleared selection remains empty on restart");
    closeSession(emptySession);

    const auto viewFile = profile.root / L"XnWidgets" / L"ObjectInspector" / L"view.ini";
    require(std::filesystem::remove(viewFile), "simulate a 0.12.2 profile without saved selection");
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
