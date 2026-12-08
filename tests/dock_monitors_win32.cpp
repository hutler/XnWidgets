#include "client_pixels_win32.hpp"
#include "split_layout.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>

namespace {
using namespace win32test;
constexpr wchar_t hostClass[] = L"XnWidgets.Workspace";
struct Screen { HMONITOR monitor; RECT work; UINT dpi; };

BOOL CALLBACK collect(HMONITOR monitor, HDC, LPRECT, LPARAM param) {
    MONITORINFO info{sizeof(info)};
    if (!GetMonitorInfoW(monitor, &info)) return FALSE;
    RECT r = info.rcWork;
    HWND probe = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, r.left + 5, r.top + 5, 16, 16,
                                 nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    UINT dpi = GetDpiForWindow(probe);
    if (probe) DestroyWindow(probe);
    if (!dpi) return FALSE;
    reinterpret_cast<std::vector<Screen>*>(param)->push_back({monitor, r, dpi});
    return TRUE;
}

void placeOn(HWND hwnd, const Screen& screen) {
    const RECT& r = screen.work;
    LONG w = (r.right - r.left) * 3 / 4, h = (r.bottom - r.top) * 2 / 3;
    require(SetWindowPos(hwnd, HWND_TOP, r.left + 5, r.top + 5, w, h, SWP_NOACTIVATE), "place host");
    require(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL) == screen.monitor &&
            GetDpiForWindow(hwnd) == screen.dpi, "host uses destination monitor DPI");
}

POINT toScreen(HWND hwnd, int x, int y) {
    POINT p{x, y};
    require(ClientToScreen(hwnd, &p), "map client to desktop");
    return p;
}
void pointer(HWND source, UINT msg, POINT p) {
    require(ScreenToClient(source, &p), "map desktop to captured window");
    DWORD_PTR result = 0;
    require(SendMessageTimeoutW(source, msg, msg == WM_LBUTTONUP ? 0 : MK_LBUTTON,
                MAKELPARAM(p.x, p.y), SMTO_ABORTIFHUNG, 3000, &result), "deliver drag input");
}

void drag(HWND source, POINT start, POINT end) {
    pointer(source, WM_LBUTTONDOWN, start);
    GUITHREADINFO input{sizeof(input)};
    require(GetGUIThreadInfo(GetWindowThreadProcessId(source, nullptr), &input) && input.hwndCapture == source,
            "tab captures the pointer");
    pointer(source, WM_MOUSEMOVE, end);
    pointer(source, WM_LBUTTONUP, end);
}

void checkTools(const wchar_t* exe, std::wstring& desktop) {
    DemoProcess demo;
    demo.start(exe, desktop);
    HWND graph = demo.window(hostClass,L"Граф — Инструменты"), sequence = demo.window(hostClass,L"Секвенсер — Инструменты");
    auto panel = [](HWND host, int x, int y) {
        const auto dpi = GetDpiForWindow(host);
        return toScreen(host,MulDiv(x,dpi,96),MulDiv(y+34,dpi,96));
    };
    auto pixels = [](HWND window) {
        RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE | RDW_UPDATENOW);
        return clientPixels(window);
    };
    const auto node = panel(graph,48,76), moved = panel(graph,79,98);
    pointer(graph,WM_LBUTTONDOWN,node);
    pointer(graph,WM_LBUTTONUP,node);
    const auto baseline = pixels(graph);
    pointer(graph,WM_LBUTTONDOWN,node);
    pointer(graph,WM_MOUSEMOVE,moved);
    require(pixels(graph) != baseline, "node moves under capture");
    SendMessageW(graph,WM_KEYDOWN,VK_ESCAPE,0);
    require(pixels(graph) == baseline, "Escape reverts a live graph gesture");
    drag(graph,node,moved);
    require(pixels(graph) != baseline, "node move is committed after release");
    auto click = [&](POINT p) {
        pointer(graph,WM_LBUTTONDOWN,p);
        pointer(graph,WM_LBUTTONUP,p);
    };
    const auto group = panel(graph,250,112);
    auto openGroup = [&] {
        click(group);
        pointer(graph,WM_LBUTTONDBLCLK,group);
        pointer(graph,WM_LBUTTONUP,group);
    };
    click(group);
    const auto parent = pixels(graph);
    openGroup();
    const auto child = pixels(graph);
    require(child != parent, "double-click opens the nested graph");
    drag(graph,panel(graph,56,102),panel(graph,88,123));
    click(panel(graph,190,195)); // Deselect before comparing views.
    const auto editedChild = pixels(graph);
    require(editedChild != child, "moving a node changes the child graph");
    click(panel(graph,42,16));
    require(pixels(graph) == parent, "Back restores the selected parent and its drawing");
    openGroup();
    require(pixels(graph) == editedChild, "reopening the subgraph preserves its edit");
    SendMessageW(graph,WM_KEYDOWN,VK_BACK,0);
    require(pixels(graph) == parent, "Backspace returns from the reopened graph");
    const auto wire = panel(sequence,155,48), later = panel(sequence,203,48);
    pointer(sequence,WM_LBUTTONDOWN,wire);
    pointer(sequence,WM_LBUTTONUP,wire);
    auto before = pixels(sequence);
    drag(sequence,wire,later);
    require(pixels(sequence) != before, "timeline clip moves in the floating tool");
    RECT body{};
    GetClientRect(graph,&body);
    drag(sequence,toScreen(sequence,12,12),toScreen(graph,body.right/2,body.bottom/2));
    require(!IsWindow(sequence) && demo.window(hostClass,L"Секвенсер — Инструменты") == graph, "tool docks into graph window");
    before = pixels(graph);
    drag(graph,panel(graph,128,12),panel(graph,215,12));
    require(pixels(graph) != before, "scrub the timeline after docking");
    const int tab = std::min<LONG>(MulDiv(112,GetDpiForWindow(graph),96),body.right/2);
    drag(graph,toScreen(graph,tab+tab/2,12),toScreen(graph,body.right/2,body.bottom/2));
    sequence = demo.window(hostClass,L"Секвенсер — Инструменты");
    require(sequence != graph, "timeline detaches into a new host");
    before = pixels(sequence);
    drag(sequence,panel(sequence,165,12),panel(sequence,250,12));
    require(pixels(sequence) != before, "scrub after tear-off");
}

void checkSingleHost(const wchar_t* exe, std::wstring& desktop) {
    DemoProcess demo;
    demo.start(exe, desktop);
    HWND main = demo.window(hostClass, L"Сцена — XnWidgets");
    HWND tool = demo.window(hostClass, L"Инспектор — XnWidgets");
    HWND form = FindWindowExW(tool, nullptr, L"#32770", L"Свойства объекта");
    RECT r{};
    GetClientRect(main, &r);
    drag(tool, toScreen(tool, 12, 12), toScreen(main, r.right / 2, r.bottom / 2));
    require(form && !IsWindow(tool) && GetParent(form) == main, "start with all tabs in one window");
    ShowWindow(main, SW_MAXIMIZE);
    GetClientRect(main, &r);
    const LONG tab = std::min<LONG>(MulDiv(112, GetDpiForWindow(main), 96), r.right / 3);
    POINT start = toScreen(main, tab * 2 + tab / 2, 12);
    POINT inside = toScreen(main, r.right / 2, r.bottom / 2);
    pointer(main, WM_LBUTTONDOWN, start);
    pointer(main, WM_MOUSEMOVE, inside);
    SendMessageW(main, WM_KEYDOWN, VK_ESCAPE, 1);
    pointer(main, WM_LBUTTONUP, inside);
    require(GetParent(form) == main, "Escape cancels tear-off");
    drag(main, start, toScreen(main, 15, 12));
    require(GetParent(form) == main, "moving along the same tab strip keeps the tab docked");
    drag(main, start, inside);
    tool = GetParent(form);
    require(tool && tool != main && GetAncestor(tool, GA_ROOT) == tool && IsWindowVisible(tool),
            "release over the source pane detaches from a maximized host");
    POINT edge = toScreen(main, 5, r.bottom / 2);
    drag(tool, toScreen(tool, 12, 12), edge);
    require(GetParent(form) == main && FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr),
            "floating inspector can dock to an edge again");
    // Cover a point on screen with a separate top-level window from the test process.
    HWND other = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"BUTTON", L"Other window",
        WS_POPUP | WS_VISIBLE, inside.x, inside.y, 100, 100, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    POINT overOther{inside.x + 50, inside.y + 50};
    require(other && WindowFromPoint(overOther) == other, "external window at release point");
    drag(main, toScreen(main, 22, 12), overOther);
    DestroyWindow(other);
    require(GetParent(form) != main && IsWindowVisible(GetParent(form)) && IsWindow(main),
            "release over another application detaches a split pane and keeps the host");
}

void checkLayoutPaint(const wchar_t* exe, std::wstring& desktop) {
    DemoProcess demo;
    demo.start(exe, desktop);
    HWND main = demo.window(hostClass, L"Сцена — XnWidgets");
    HWND tool = demo.window(hostClass, L"Инспектор — XnWidgets");
    // Dock before moving the main window so the starting windows cannot overlap.
    RECT client{};
    GetClientRect(main, &client);
    drag(tool, toScreen(tool, 12, 12), toScreen(main, client.right - 4, client.bottom / 2));
    HWND bar = FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr);
    require(bar && !IsWindow(tool), "scene and live property grid share a divider");
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int width = std::min<LONG>(820, work.right - work.left - 100);
    const int height = std::min<LONG>(500, work.bottom - work.top - 80);
    require(SetWindowPos(main, HWND_TOP, work.left + 12, work.top + 10, width, height, SWP_NOACTIVATE),
            "position workspace for paint comparison");
    constexpr UINT repaint = RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW;
    RedrawWindow(main, nullptr, nullptr, repaint);
    const auto reference = clientPixels(main);
    require(!reference.empty() && std::any_of(reference.begin(), reference.end(),
            [&](DWORD p) { return p != reference.front(); }), "visible workspace pixels");
    auto verify = [&](const char* description) {
        const auto actual = clientPixels(main);
        RedrawWindow(main, nullptr, nullptr, repaint);
        require(actual == clientPixels(main), description);
    };
    auto divider = bounds(bar);
    const POINT grab{(divider.left + divider.right) / 2, (divider.top + divider.bottom) / 2};
    pointer(bar, WM_LBUTTONDOWN, grab);
    for (int i = 0; i < 10; ++i) {
        const int offset = (i % 2 ? -1 : 1) * (15 + 5 * i);
        pointer(bar, WM_MOUSEMOVE, {grab.x + offset, grab.y});
        require(std::abs(bounds(bar).left - divider.left - offset) <= 2, "divider follows live mouse input");
        verify("live divider move left stale pixels before release");
    }
    pointer(bar, WM_LBUTTONUP, grab);
    for (int i = 1; i <= 10; ++i) {
        require(SetWindowPos(main, nullptr, work.left + 12 + i % 4, work.top + 10 + i % 3,
                             width + (i * 13) % 70, height + (i * 9) % 50, SWP_NOZORDER | SWP_NOACTIVATE),
                "resize workspace with attached inspector");
        verify("host resize left stale pixels");
    }
}

enum class RightDrop { coveredEdge, outerQuarter, resizeBorder };

struct NotesProfile {
    std::filesystem::path root = std::filesystem::temp_directory_path() /
        (L"XnNotes-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    std::filesystem::path file = root / L"XnWidgets" / L"Notes" / L"layout.xndock";
    NotesProfile() {
        require(std::filesystem::create_directory(root), "create private Notes profile");
        require(SetEnvironmentVariableW(L"LOCALAPPDATA", root.c_str()), "pass private profile to Notes");
    }
    ~NotesProfile() {
        std::error_code ec;
        // Only remove the file and directories owned by this test process.
        for (auto path : {file, file.parent_path()/L"language.txt", file.parent_path(), root / L"XnWidgets", root}) std::filesystem::remove(path, ec);
    }
};

void closeNotes(DemoProcess& demo, HWND main, DWORD expectedCode = 0) {
    SendMessageW(main, WM_CLOSE, 0, 0);
    DWORD code;
    require(WaitForSingleObject(demo.process, 5000) == WAIT_OBJECT_0 && GetExitCodeProcess(demo.process, &code) &&
            code == expectedCode, "Notes exits with the expected layout save result");
}

void maximizeNotes(HWND main, bool maximize) {
    require(PostMessageW(main, WM_SYSCOMMAND, maximize ? SC_MAXIMIZE : SC_RESTORE, 0), "queue window command");
    for (int i = 0; i < 100; ++i) {
        SendMessageW(main, WM_NULL, 0, 0);
        if (bool(IsZoomed(main)) == maximize) return;
        Sleep(10);
    }
    require(false, "Notes applied maximize or restore on its own UI thread");
}

RECT restoredBounds(HWND window, const RECT& expected) {
    // SC_RESTORE clears WS_MAXIMIZE before the animated move finishes on some desktops.
    RECT r{};
    for (int i = 0; i < 150; ++i) {
        r = bounds(window);
        if (EqualRect(&r, &expected)) break;
        Sleep(10);
    }
    return r;
}

void checkNotesRestarts(const wchar_t* exe, std::wstring& desktop, const NotesProfile& profile) {
    constexpr auto draftTitle = L"Черновик — Заметки", infoTitle = L"Сведения — Заметки";
    RECT mainRect{}, toolRect{}, splitRect{};
    {
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, draftTitle), tool = demo.window(hostClass, infoTitle);
        for (auto w : {main, tool}) {
            const auto r = bounds(w);
            require(SetWindowPos(w, nullptr, r.left + 13, r.top + 17, r.right - r.left - 23, r.bottom - r.top - 29,
                                 SWP_NOZORDER | SWP_NOACTIVATE), "customize window bounds");
        }
        mainRect = bounds(main);
        toolRect = bounds(tool);
        maximizeNotes(main, true);
        closeNotes(demo, main);
        require(std::filesystem::file_size(profile.file) > 0, "layout saved to isolated user profile");
    }
    {
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, draftTitle), tool = demo.window(hostClass, infoTitle);
        require(IsZoomed(main), "maximized host restored");
        maximizeNotes(main, false);
        auto a = restoredBounds(main, mainRect), b = bounds(tool);
        require(EqualRect(&a, &mainRect) && EqualRect(&b, &toolRect), "both normal window rectangles restored exactly");
        RECT r{};
        GetClientRect(main, &r);
        drag(tool, toScreen(tool, 12, 12), toScreen(main, r.right - 5, r.bottom / 2));
        HWND bar = FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr);
        auto handle = bounds(bar);
        const POINT grab{(handle.left + handle.right) / 2, (handle.top + handle.bottom) / 2};
        const POINT end{grab.x - r.right / 9, grab.y};
        pointer(bar, WM_LBUTTONDOWN, grab);
        pointer(bar, WM_MOUSEMOVE, end);
        pointer(bar, WM_LBUTTONUP, end);
        splitRect = bounds(bar);
        require(splitRect.left < handle.left - 2 && !IsWindow(tool), "resize right split before shutdown");
        closeNotes(demo, main);
    }
    {
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, L"Черновик + Сведения — Заметки");
        HWND bar = FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr);
        HWND draft = FindWindowExW(main, nullptr, L"#32770", L"Черновик");
        HWND info = FindWindowExW(main, nullptr, L"#32770", L"Сведения");
        auto r = bounds(bar);
        if (!EqualRect(&r, &splitRect)) {
            std::fprintf(stderr, "divider before (%ld,%ld)-(%ld,%ld), after (%ld,%ld)-(%ld,%ld)\n",
                splitRect.left, splitRect.top, splitRect.right, splitRect.bottom, r.left, r.top, r.right, r.bottom);
        }
        require(EqualRect(&r, &splitRect) && IsWindowVisible(draft) && IsWindowVisible(info) &&
                std::abs(bounds(draft).right - r.left) <= 1 && std::abs(bounds(info).left - r.right) <= 1,
                "resized divider and both panels return to the same sides");
        const POINT firstTab = toScreen(main, 16, 12);
        drag(main, {bounds(info).left + 14, firstTab.y}, firstTab);
        require(IsWindowVisible(info) && !IsWindowVisible(draft) && !IsWindow(bar), "second tab selected before exit");
        closeNotes(demo, main);
    }
    {
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, infoTitle);
        HWND draft = FindWindowExW(main, nullptr, L"#32770", L"Черновик");
        HWND info = FindWindowExW(main, nullptr, L"#32770", L"Сведения");
        require(draft && info && IsWindowVisible(info) && !IsWindowVisible(draft) &&
                !FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr), "restored tab group selects second tab");
        const auto first = toScreen(main, 16, 12);
        pointer(main, WM_LBUTTONDOWN, first);
        pointer(main, WM_LBUTTONUP, first);
        require(IsWindowVisible(draft) && !IsWindowVisible(info), "draft remains the first tab");
        RECT area{};
        GetClientRect(main, &area);
        const auto tab = std::min<LONG>(MulDiv(112, GetDpiForWindow(main), 96), area.right / 2);
        drag(main, toScreen(main, tab + tab / 2, 12), toScreen(main, area.right / 2, area.bottom / 2));
        HWND tornOff = GetParent(info);
        require(tornOff != main && IsWindowVisible(tornOff), "tear second tab out of restored group");
        toolRect = bounds(tornOff);
        closeNotes(demo, main);
    }
    {
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, draftTitle);
        auto r = bounds(demo.window(hostClass, infoTitle));
        require(EqualRect(&r, &toolRect), "newly detached panel reopens at its tear-off position and size");
        closeNotes(demo, main);
    }
    {
        std::ofstream(profile.file, std::ios::trunc) << "XnDock 1 1\nwindow";
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, draftTitle);
        require(demo.window(hostClass, infoTitle) != main, "truncated layout opens both default windows");
        closeNotes(demo, main);
    }
    {
        // A saved screen which is no longer present, with a different scale and work area.
        const auto primary = MonitorFromPoint({0,0}, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO screen{sizeof(screen)};
        require(GetMonitorInfoW(primary, &screen), "read current primary work area");
        std::ofstream(profile.file, std::ios::trunc) << "XnDock 1 1\nwindow \"absent\" 192 8000 4000 "
            "7500 3900 600 400 0\ntabs 20 2 10 20\n";
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, infoTitle);
        const auto r = bounds(main);
        const auto dpi = GetDpiForWindow(main);
        require(MonitorFromWindow(main, MONITOR_DEFAULTTONULL) == primary &&
                r.right == screen.rcWork.right && r.bottom == screen.rcWork.bottom &&
                r.right - r.left == std::min<LONG>(screen.rcWork.right - screen.rcWork.left, MulDiv(600, dpi, 192)) &&
                r.bottom - r.top == std::min<LONG>(screen.rcWork.bottom - screen.rcWork.top, MulDiv(400, dpi, 192)),
                "missing monitor remaps to the current work area with its current DPI");
        // Deny replacement and verify the previous complete layout survives the failed save.
        HANDLE lock = CreateFileW(profile.file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        require(lock != INVALID_HANDLE_VALUE, "lock previous layout");
        closeNotes(demo, main, 1);
        CloseHandle(lock);
        std::ifstream previous(profile.file);
        std::string header, frame;
        require(std::getline(previous, header) && std::getline(previous, frame) && frame.find("absent") != std::string::npos,
                "failed replacement preserves the previous layout");
    }
}

HMENU viewMenu(HWND host, bool detailsVisible, bool english=false) {
    HMENU bar = GetMenu(host), menu = GetSubMenu(bar, 0);
    wchar_t caption[64]{};
    require(menu && GetMenuStringW(bar, 0, caption, 64, MF_BYPOSITION) && std::wstring(caption) == (english ? L"View" : L"Вид"),
            "native View menu on workspace host");
    require(GetMenuStringW(menu, 0, caption, 64, MF_BYPOSITION) && std::wstring(caption) == (english ? L"Details" : L"Сведения") &&
            GetMenuStringW(menu, 2, caption, 64, MF_BYPOSITION) && std::wstring(caption) == (english ? L"Reset layout" : L"Сбросить раскладку"),
            "toggle and reset commands available");
    require(bool(GetMenuState(menu, 0, MF_BYPOSITION) & MF_CHECKED) == detailsVisible, "panel checkmark");
    return menu;
}

void viewCommand(HWND host, bool visible, int item = 0) {
    const UINT command = GetMenuItemID(viewMenu(host, visible), item);
    SendMessageW(host, WM_COMMAND, command, 0);
}

void checkNotesView(const wchar_t* exe, std::wstring& desktop, const NotesProfile& profile) {
    constexpr auto draftTitle = L"Черновик — Заметки", infoTitle = L"Сведения — Заметки";
    RECT initialMain{}, initialTool{}, floating{}, divider{};
    {
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, draftTitle), tool = demo.window(hostClass, infoTitle);
        initialMain = bounds(main);
        initialTool = bounds(tool);
        require(SetWindowPos(tool, nullptr, initialTool.left + 13, initialTool.top + 17, initialTool.right - initialTool.left - 19,
                             initialTool.bottom - initialTool.top - 23, SWP_NOZORDER | SWP_NOACTIVATE), "move floating details");
        floating = bounds(tool);
        maximizeNotes(tool, true);
        const auto dpi=GetDpiForWindow(tool);
        const auto cross=toScreen(tool,MulDiv(95,dpi,96),MulDiv(17,dpi,96));
        drag(tool,cross,toScreen(tool,10,10));
        viewMenu(tool,true);
        pointer(tool,WM_LBUTTONDOWN,cross);
        SendMessageW(tool,WM_KEYDOWN,VK_ESCAPE,0);
        pointer(tool,WM_LBUTTONUP,cross);
        require(IsWindowVisible(tool),"cancelled tab close leaves floating host open");
        pointer(tool,WM_LBUTTONDOWN,cross);
        pointer(tool,WM_LBUTTONUP,cross);
        require(!IsWindowVisible(tool) && IsWindowVisible(main), "hide single-panel floating window");
        viewMenu(main, false);
        closeNotes(demo, main);
    }
    {
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, draftTitle);
        HWND host = nullptr;
        while ((host = FindWindowExW(nullptr, host, hostClass, nullptr))) {
            DWORD pid;
            GetWindowThreadProcessId(host, &pid);
            require(pid != demo.pid || host == main || !IsWindowVisible(host), "floating window stays hidden after restart");
        }
        viewCommand(main, false);
        HWND tool = demo.window(hostClass, infoTitle);
        require(IsZoomed(tool), "previously maximized floating panel stays maximized when shown");
        maximizeNotes(tool, false);
        RECT r = restoredBounds(tool, floating);
        if (!EqualRect(&r, &floating)) {
            std::fprintf(stderr, "floating normal bounds before (%ld,%ld)-(%ld,%ld), restored (%ld,%ld)-(%ld,%ld)\n",
                floating.left, floating.top, floating.right, floating.bottom, r.left, r.top, r.right, r.bottom);
            std::ifstream snapshot(profile.file);
            for (std::string line; std::getline(snapshot, line);) std::fprintf(stderr, "%s\n", line.c_str());
        }
        require(EqualRect(&r, &floating), "floating panel returns to previous outer rectangle");
        GetClientRect(main, &r);
        drag(tool, toScreen(tool, 12, 12), toScreen(main, r.right - 5, r.bottom / 2));
        HWND bar = FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr);
        const auto half = bounds(bar);
        POINT grab{(half.left + half.right) / 2, (half.top + half.bottom) / 2}, end{grab.x - r.right / 9, grab.y};
        pointer(bar, WM_LBUTTONDOWN, grab);
        pointer(bar, WM_MOUSEMOVE, end);
        pointer(bar, WM_LBUTTONUP, end);
        divider = bounds(bar);
        require(divider.left < half.left - 2, "non-default divider position");
        viewCommand(main, true);
        HWND draft = FindWindowExW(main, nullptr, L"#32770", L"Черновик");
        require(!IsWindow(bar) && bounds(draft).right > divider.right && IsWindowVisible(main), "hidden split frees its space");
        closeNotes(demo, main);
    }
    {
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, draftTitle);
        HWND info = FindWindowExW(main, nullptr, L"#32770", L"Сведения");
        require(info && !IsWindowVisible(info) && !FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr),
                "right split stays hidden across restart");
        viewCommand(main, false);
        auto r = bounds(FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr));
        require(EqualRect(&divider, &r) && IsWindowVisible(info) && std::abs(bounds(info).left - r.right) <= 1,
                "right split restored at exact divider position");
        const auto tab = toScreen(main, 16, 12);
        drag(main, {bounds(info).left + 14, tab.y}, tab);
        const auto dpi=GetDpiForWindow(main);
        const auto cross=toScreen(main,MulDiv(112+95,dpi,96),MulDiv(17,dpi,96));
        pointer(main,WM_LBUTTONDOWN,cross);
        pointer(main,WM_LBUTTONUP,cross);
        viewMenu(main,false);
        closeNotes(demo, main);
    }
    {
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, draftTitle);
        HWND info = FindWindowExW(main, nullptr, L"#32770", L"Сведения");
        require(info && !IsWindowVisible(info), "second tab stays hidden after restart");
        viewCommand(main, false);
        require(IsWindowVisible(info) && !FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr), "restored tab selected");
        const auto first = toScreen(main, 16, 12);
        pointer(main, WM_LBUTTONDOWN, first);
        pointer(main, WM_LBUTTONUP, first);
        require(!IsWindowVisible(info), "first tab is still Draft");
        HWND title = FindWindowExW(info, nullptr, L"Edit", nullptr);
        SendMessageW(title, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"До сброса"));
        const auto dpi=GetDpiForWindow(main);
        const auto cross=toScreen(main,MulDiv(112+95,dpi,96),MulDiv(17,dpi,96));
        pointer(main,WM_LBUTTONDOWN,cross);
        pointer(main,WM_LBUTTONUP,cross);
        require(!IsWindowVisible(info),"closing an inactive tab keeps the draft selected");
        viewMenu(main,false);
        viewCommand(main, false, 2);
        HWND tool = demo.window(hostClass, infoTitle);
        wchar_t value[32]{};
        SendMessageW(title, WM_GETTEXT, 32, reinterpret_cast<LPARAM>(value));
        require(GetParent(info) == tool && IsWindowVisible(title) && std::wstring(value) == L"До сброса",
                "reset shows the hidden panel with its live edits");
        viewMenu(tool, true);
        closeNotes(demo, main);
    }
    {
        DemoProcess demo;
        demo.start(exe, desktop);
        HWND main = demo.window(hostClass, draftTitle), tool = demo.window(hostClass, infoTitle);
        const auto a = bounds(main), b = bounds(tool);
        require(EqualRect(&a, &initialMain) && EqualRect(&b, &initialTool), "reset initial two window layout survives restart");
        auto draft=FindWindowExW(main,nullptr,L"#32770",L"Черновик");
        auto info=FindWindowExW(tool,nullptr,L"#32770",L"Сведения");
        auto edit=FindWindowExW(info,nullptr,L"Edit",nullptr);
        auto language=FindWindowExW(draft,nullptr,L"Button",nullptr);
        require(edit && language,"mounted title field and language button");
        SendMessageW(edit,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"План-abcd"));
        SendMessageW(edit,EM_SETSEL,5,8);
        SendMessageW(language,BM_CLICK,0,0);
        require(demo.window(hostClass,L"Details — Notes")==tool &&
                demo.window(hostClass,L"Draft — Notes")==main,"same localized hosts");
        wchar_t value[32]{};
        SendMessageW(edit,WM_GETTEXT,32,reinterpret_cast<LPARAM>(value));
        require(std::wstring(value)==L"План-abcd" && SendMessageW(edit,EM_GETSEL,0,0)==MAKELONG(5,8),
                "language switch retains text and selection");
        SendMessageW(edit,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(L"Z"));
        auto cross=toScreen(tool,MulDiv(95,GetDpiForWindow(tool),96),MulDiv(17,GetDpiForWindow(tool),96));
        pointer(tool,WM_LBUTTONDOWN,cross);
        pointer(tool,WM_LBUTTONUP,cross);
        require(!IsWindowVisible(tool),"localized tab closes");
        SendMessageW(main,WM_COMMAND,GetMenuItemID(viewMenu(main,false,true),0),0);
        SendMessageW(edit,WM_GETTEXT,32,reinterpret_cast<LPARAM>(value));
        require(IsWindowVisible(edit) && GetParent(info)==tool && std::wstring(value)==L"План-Zd" &&
                SendMessageW(edit,EM_GETSEL,0,0)==MAKELONG(6,6),"View Details restores live field and caret");
        viewMenu(tool,true,true);
        closeNotes(demo, main);
    }
    {
        DemoProcess demo;
        demo.start(exe, desktop);
        auto main=demo.window(hostClass,L"Draft — Notes");
        auto tool=demo.window(hostClass,L"Details — Notes");
        viewMenu(tool,true,true);
        auto draft=FindWindowExW(main,nullptr,L"#32770",L"Draft");
        auto language=FindWindowExW(draft,nullptr,L"Button",nullptr);
        require(language,"language button available after restart");
        SendMessageW(language,BM_CLICK,0,0);
        viewMenu(main,true);
        closeNotes(demo, main);
    }
}

void checkNotes(const wchar_t* exe, std::wstring& desktop) {
    DemoProcess demo;
    demo.start(exe, desktop);
    HWND main = demo.window(hostClass, L"Черновик — Заметки");
    HWND tool = demo.window(hostClass, L"Сведения — Заметки");
    HWND draft = FindWindowExW(main, nullptr, L"#32770", L"Черновик");
    HWND info = FindWindowExW(tool, nullptr, L"#32770", L"Сведения");
    HWND body = FindWindowExW(draft, nullptr, L"Edit", nullptr);
    HWND title = FindWindowExW(info, nullptr, L"Edit", nullptr);
    require(body && title && IsWindowVisible(body) && IsWindowVisible(title), "two independent public panel forms");
    SendMessageW(title, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"Проверка черновика"));
    auto replaceBody = [&](const wchar_t* value) {
        SendMessageW(body, EM_SETSEL, 0, -1);
        SendMessageW(body, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(value));
    };
    replaceBody(L"один два\r\nтри четыре");
    require(FindWindowExW(info, nullptr, L"Static", L"Слов в заметке: 4"), "callback updates another window by panel ID");

    RECT r{};
    GetClientRect(main, &r);
    drag(tool, toScreen(tool, 18, 12), toScreen(main, r.right - 5, r.bottom / 2));
    HWND bar = FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr);
    require(!IsWindow(tool) && GetParent(info) == main && bar && IsWindowVisible(title), "two forms dock side by side");
    const RECT handle = bounds(bar);
    const POINT grab{(handle.left + handle.right) / 2, (handle.top + handle.bottom) / 2};
    pointer(bar, WM_LBUTTONDOWN, grab);
    pointer(bar, WM_MOUSEMOVE, {grab.x + 25, grab.y});
    pointer(bar, WM_LBUTTONUP, {grab.x + 25, grab.y});
    require(std::abs(bounds(bar).left - handle.left - 25) <= 2, "independent app resizes its panels");

    const POINT tabs = toScreen(main, 22, 12);
    drag(main, {bounds(info).left + 14, tabs.y}, tabs);
    require(IsWindowVisible(title) && !IsWindowVisible(body) && !IsWindow(bar), "joining tabs hides only the inactive form");
    const auto tab = MulDiv(112, GetDpiForWindow(main), 96);
    drag(main, toScreen(main, tab + tab / 2, 12), toScreen(main, r.right / 2, r.bottom / 2));
    HWND floating = GetParent(info);
    require(floating != main && IsWindowVisible(floating) && IsWindowVisible(body), "tear-off restores two independent windows");
    wchar_t saved[80]{};
    SendMessageW(title, WM_GETTEXT, 80, reinterpret_cast<LPARAM>(saved));
    require(std::wstring(saved) == L"Проверка черновика", "title survives split, tab and tear-off");
    SendMessageW(body, WM_GETTEXT, 80, reinterpret_cast<LPARAM>(saved));
    require(std::wstring(saved) == L"один два\r\nтри четыре", "multiline text survives panel moves");
    replaceBody(L"два слова");
    require(FindWindowExW(info, nullptr, L"Static", L"Слов в заметке: 2"), "callbacks still reach the detached form");
    SendMessageW(floating, WM_CLOSE, 0, 0);
    require(IsWindow(main) && GetParent(info) == main, "closing the auxiliary host returns the panel to the main host");
}

void checkRightDock(const wchar_t* exe, std::wstring& desktop, RightDrop drop) {
    DemoProcess demo;
    demo.start(exe, desktop);
    HWND main = demo.window(hostClass, L"Сцена — XnWidgets");
    HWND tool = demo.window(hostClass, L"Инспектор — XnWidgets");
    HWND form = FindWindowExW(tool, nullptr, L"#32770", L"Свойства объекта");
    if (drop != RightDrop::resizeBorder) ShowWindow(main, SW_MAXIMIZE);
    RECT r{};
    GetClientRect(main, &r);
    const bool overlap = drop == RightDrop::coveredEdge;
    int x = r.right * 4 / 5;
    if (overlap) x = r.right - 1;
    if (drop == RightDrop::resizeBorder) x = r.right;
    const POINT end = toScreen(main, x, r.bottom / 2);
    const POINT pos = overlap ? POINT{end.x - 140, end.y - 110} : toScreen(main, 15, 50);
    HWND blocker = nullptr;
    if (overlap) {
        blocker = CreateWindowExW(WS_EX_NOACTIVATE, L"BUTTON", L"Other application", WS_POPUP | WS_VISIBLE,
            end.x - 30, end.y - 30, 60, 60, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        require(blocker && WindowFromPoint(end) == blocker, "external window initially covers the target");
    }
    require(SetWindowPos(tool, HWND_TOPMOST, pos.x, pos.y, 350, 260, SWP_NOACTIVATE), "place floating inspector");
    const POINT start = toScreen(tool, 18, 12);
    if (overlap) {
        const LONG_PTR style = GetWindowLongPtrW(tool, GWL_EXSTYLE);
        require(GetAncestor(WindowFromPoint(end), GA_ROOT) == tool, "floating inspector covers right edge");
        pointer(tool, WM_LBUTTONDOWN, start);
        pointer(tool, WM_MOUSEMOVE, end);
        require(!IsWindowVisible(FindWindowExW(main, nullptr, L"STATIC", L"Предпросмотр стыковки")),
                "another application between the two hosts blocks docking");
        pointer(tool, WM_LBUTTONUP, end);
        require(GetParent(form) == tool, "blocked drop keeps the existing floating window");
        DestroyWindow(blocker);
        pointer(tool, WM_LBUTTONDOWN, start);
        pointer(tool, WM_MOUSEMOVE, end);
        SendMessageW(tool, WM_KEYDOWN, VK_ESCAPE, 1);
        pointer(tool, WM_LBUTTONUP, end);
        require(GetParent(form) == tool && GetWindowLongPtrW(tool, GWL_EXSTYLE) == style &&
                GetAncestor(WindowFromPoint(end), GA_ROOT) == tool, "cancel restores the floating inspector");
    }
    pointer(tool, WM_LBUTTONDOWN, start);
    pointer(tool, WM_MOUSEMOVE, end);
    GUITHREADINFO input{sizeof(input)};
    require(GetGUIThreadInfo(GetWindowThreadProcessId(tool, nullptr), &input) && input.hwndCapture == tool,
            "floating tab retains capture above the destination");
    HWND frame = FindWindowExW(main, nullptr, L"STATIC", L"Предпросмотр стыковки");
    require(frame && IsWindowVisible(frame), "right drop preview is visible");
    const RECT outline = bounds(frame);
    const POINT half = toScreen(main, r.right / 2, 0), right = toScreen(main, r.right, 0);
    require(std::abs(outline.left - half.x) <= MulDiv(10, GetDpiForWindow(main), 96) &&
            std::abs(outline.right - right.x) <= 1, "preview outlines the right half of the scene");
    pointer(tool, WM_LBUTTONUP, end);
    HWND divider = FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr);
    require(!IsWindow(tool) && GetParent(form) == main && divider && IsWindowVisible(form) &&
            std::abs(bounds(form).left - bounds(divider).right) <= 1 &&
            std::abs(bounds(form).right - right.x) <= 1, "live inspector docks to the right of the divider");
}

void checkGuides(const wchar_t* exe, std::wstring& desktop, int choice) {
    DemoProcess demo;
    demo.start(exe, desktop);
    HWND main = demo.window(hostClass, L"Сцена — XnWidgets");
    HWND tool = demo.window(hostClass, L"Инспектор — XnWidgets");
    HWND form = FindWindowExW(tool, nullptr, L"#32770", L"Свойства объекта");
    // Drop a Scene tab onto the live Inspector; the targets must be visible above its native controls.
    RECT r{};
    GetClientRect(tool, &r);
    const POINT middle = toScreen(tool, r.right / 2, r.bottom / 2);
    const POINT start = toScreen(main, 20, 12);
    const wchar_t* names[]{L"Добавить во вкладки", L"Пристыковать слева", L"Пристыковать справа",
                           L"Пристыковать сверху", L"Пристыковать снизу"};
    pointer(main, WM_LBUTTONDOWN, start);
    pointer(main, WM_MOUSEMOVE, middle);
    HWND tiles[5]{};
    for (int i = 0; i < 5; ++i) {
        tiles[i] = FindWindowExW(tool, nullptr, L"STATIC", names[i]);
        require(tiles[i] && IsWindowVisible(tiles[i]), "all five dock targets visible above Inspector");
    }
    const auto center = [](HWND tile) {
        const auto rect = bounds(tile);
        return POINT{(rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2};
    };
    const POINT c = center(tiles[0]);
    require(center(tiles[1]).x < c.x && center(tiles[2]).x > c.x &&
            center(tiles[3]).y < c.y && center(tiles[4]).y > c.y, "target directions match their positions");
    const POINT end = center(tiles[choice]);
    const auto before = clientPixels(tiles[choice]);
    pointer(main, WM_MOUSEMOVE, end);
    if (choice) require(before != clientPixels(tiles[choice]), "hover highlights the chosen direction");
    HWND frame = FindWindowExW(tool, nullptr, L"STATIC", L"Предпросмотр стыковки");
    require(IsWindowVisible(frame), "drop displays its outline");
    const RECT outline = bounds(frame);
    const POINT origin = toScreen(tool, 0, 0), right = toScreen(tool, r.right, 0);
    if (choice == 1) require(outline.left == origin.x && outline.right < c.x, "left preview");
    if (choice == 2) require(outline.left > c.x && std::abs(outline.right - right.x) <= 1, "right preview");
    if (choice == 3) require(outline.top == origin.y && outline.bottom < c.y, "top preview");
    if (choice == 4) require(outline.top > origin.y + r.bottom / 3 && outline.bottom > c.y, "bottom preview");
    if (!choice) {
        pointer(main, WM_MOUSEMOVE, start);
        for (auto tile : tiles) require(!IsWindowVisible(tile), "leaving the receiver hides its targets");
        pointer(main, WM_MOUSEMOVE, end);
        SendMessageW(main, WM_KEYDOWN, VK_ESCAPE, 1);
        require(GetParent(form) == tool && !IsWindowVisible(frame), "Escape clears the preview");
        for (auto tile : tiles) require(!IsWindowVisible(tile), "Escape hides all targets");
        pointer(main, WM_LBUTTONDOWN, start);
        pointer(main, WM_MOUSEMOVE, end);
    }
    pointer(main, WM_LBUTTONUP, end);
    for (auto tile : tiles) require(!IsWindowVisible(tile), "targets disappear after drop");
    HWND bar = FindWindowExW(tool, nullptr, L"XnWidgets.Splitter", nullptr);
    if (!choice) {
        require(!bar && !IsWindowVisible(form) && IsWindow(main), "center joins the receiver's tab group");
        return;
    }
    require(IsWindowVisible(bar) && IsWindowVisible(form), "side drop keeps both panes visible");
    const RECT divider = bounds(bar);
    if (choice == 1) require(std::abs(outline.right - divider.left) <= 1, "left result matches preview");
    if (choice == 2) require(std::abs(outline.left - divider.right) <= 1, "right result matches preview");
    if (choice == 3) require(std::abs(outline.bottom - divider.top) <= 1, "top result matches preview");
    if (choice == 4) require(std::abs(outline.top - divider.bottom) <= 1, "bottom result matches preview");
}

enum class CaptionDrop { onArrow, away, cancel };

void checkCaption(const wchar_t* exe, std::wstring& desktop, CaptionDrop drop) {
    DemoProcess demo;
    demo.start(exe, desktop);
    HWND main = demo.window(hostClass, L"Сцена — XnWidgets");
    HWND tool = demo.window(hostClass, L"Инспектор — XnWidgets");
    HWND form = FindWindowExW(tool, nullptr, L"#32770", L"Свойства объекта");
    const RECT original = bounds(tool);
    const POINT grab{original.left + 65, toScreen(tool, 0, 0).y - 12};
    DWORD_PTR result{};
    SendMessageTimeoutW(tool, WM_NCLBUTTONDOWN, HTCAPTION, MAKELPARAM(grab.x, grab.y), SMTO_BLOCK, 100, &result);
    // Drive the native move notifications on the private desktop without moving the user's pointer.
    SendMessageW(tool, WM_ENTERSIZEMOVE, 0, 0);
    RECT body{};
    GetClientRect(main, &body);
    auto move = [&](POINT p) {
        RECT proposed = original;
        OffsetRect(&proposed, p.x - grab.x, p.y - grab.y);
        SendMessageW(tool, WM_MOVING, 0, reinterpret_cast<LPARAM>(&proposed));
        SetWindowPos(tool, nullptr, proposed.left, proposed.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    };
    move(toScreen(main, body.right / 3, body.bottom / 3));
    HWND tile = FindWindowExW(main, nullptr, L"STATIC", L"Пристыковать справа");
    require(IsWindowVisible(tile), "moving floating window by caption reveals targets");
    const RECT button = bounds(tile);
    const POINT end = drop == CaptionDrop::away ? toScreen(main, body.right / 3, body.bottom / 3) :
        POINT{(button.left + button.right) / 2, (button.top + button.bottom) / 2};
    move(end);
    require(bool(IsWindowVisible(FindWindowExW(main, nullptr, L"STATIC", L"Предпросмотр стыковки"))) ==
            (drop != CaptionDrop::away), "caption previews docking only on a target");
    if (drop == CaptionDrop::cancel) SetWindowPos(tool, nullptr, original.left, original.top, 0, 0,
                                                  SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(tool, WM_EXITSIZEMOVE, 0, 0);
    require(!IsWindowVisible(tile), "finishing native move clears guides");
    if (drop != CaptionDrop::onArrow) require(GetParent(form) == tool, "free placement and cancellation keep the window floating");
    else require(GetParent(form) == main && FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr),
                 "releasing native move on right guide docks the floating inspector");
}

void roundTrip(const wchar_t* exe, std::wstring& desktop, const Screen& dest, const Screen& origin) {
    DemoProcess demo;
    demo.start(exe, desktop);
    HWND main = demo.window(hostClass, L"Сцена — XnWidgets");
    HWND tool = demo.window(hostClass, L"Инспектор — XnWidgets");
    HWND form = FindWindowExW(tool, nullptr, L"#32770", L"Свойства объекта");
    require(form && IsWindowVisible(form), "inspector has an embedded property form");
    placeOn(main, dest);
    placeOn(tool, origin);
    RECT body{};
    GetClientRect(main, &body);
    POINT center = toScreen(main, body.right / 2, body.bottom / 2);
    drag(tool, toScreen(tool, 12, 12), center);
    require(!IsWindow(tool) && demo.window(hostClass, L"Инспектор — XnWidgets") == main,
            "central drop activates inspector in original host and closes empty tool");
    require(GetParent(form) == main && GetDpiForWindow(form) == dest.dpi && IsWindowVisible(form),
            "live property grid follows dock to destination monitor");

    // Click the third tab and release on the other screen, outside any host.
    const LONG tab = std::min<LONG>(MulDiv(112, dest.dpi, 96), body.right / 3);
    POINT empty{(origin.work.left + origin.work.right) / 2, (origin.work.top + origin.work.bottom) / 2};
    drag(main, toScreen(main, 2 * tab + tab / 2, 12), empty);
    tool = demo.window(hostClass, L"Инспектор — XnWidgets");
    require(tool != main && demo.window(hostClass, L"Сцена — XnWidgets") == main, "detach keeps the main host");
    require(GetParent(form) == tool && GetDpiForWindow(form) == origin.dpi && IsWindowVisible(form),
            "same property grid survives detach");
    auto floated = bounds(tool);
    MONITORINFO originInfo{sizeof(originInfo)};
    require(GetMonitorInfoW(origin.monitor, &originInfo), "read floating monitor work area");
    auto work = originInfo.rcWork;
    require(MonitorFromWindow(tool, MONITOR_DEFAULTTONULL) == origin.monitor &&
            GetDpiForWindow(tool) == origin.dpi &&
            floated.right - floated.left == std::min<LONG>(MulDiv(480, origin.dpi, 96), work.right - work.left) &&
            floated.bottom - floated.top == std::min<LONG>(MulDiv(360, origin.dpi, 96), work.bottom - work.top),
            "floating inspector uses destination DPI and logical size");
    POINT edge = toScreen(main, body.right - 5, body.bottom / 2);
    drag(tool, toScreen(tool, 12, 12), edge);
    require(!IsWindow(tool) && demo.window(hostClass, L"Сцена + Инспектор — XnWidgets") == main,
            "edge drop creates a split with the inspector");
    HWND bar = FindWindowExW(main, nullptr, L"XnWidgets.Splitter", nullptr);
    auto checkBar = [&](UINT dpi) {
        RECT r = bounds(bar);
        require(std::abs((r.right - r.left) - MulDiv(xn::ui::splitterThickness, dpi, 96)) <= 1,
                "splitter width follows host DPI");
    };
    checkBar(dest.dpi);
    placeOn(main, origin);
    checkBar(origin.dpi);
    std::printf("PASS inspector dock, detach, edge dock and move host: %u -> %u DPI\n", origin.dpi, dest.dpi);
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) return 1;
    const bool mixed = std::wstring(argv[2]) == L"--mixed";
    bool unavailable = false;
    int status = win32test::onDesktop([&](std::wstring& desktop) {
        if (std::wstring(argv[2]) == L"--tools") { checkTools(argv[1],desktop); return; }
        if (std::wstring(argv[2]) == L"--notes" || std::wstring(argv[2]) == L"--notes-restart" || std::wstring(argv[2]) == L"--notes-view") {
            NotesProfile profile;
            if (std::wstring(argv[2]) == L"--notes") checkNotes(argv[1], desktop);
            else if (std::wstring(argv[2]) == L"--notes-view") checkNotesView(argv[1], desktop, profile);
            else checkNotesRestarts(argv[1], desktop, profile);
            return;
        }
        if (std::wstring(argv[2]) == L"--caption") {
            for (auto drop : {CaptionDrop::onArrow, CaptionDrop::away, CaptionDrop::cancel})
                checkCaption(argv[1], desktop, drop);
            return;
        }
        if (std::wstring(argv[2]) == L"--guides") {
            for (int i = 0; i < 5; ++i) checkGuides(argv[1], desktop, i);
            return;
        }
        if (std::wstring(argv[2]) == L"--right") {
            for (auto drop : {RightDrop::coveredEdge, RightDrop::outerQuarter, RightDrop::resizeBorder})
                checkRightDock(argv[1], desktop, drop);
            return;
        }
        if (std::wstring(argv[2]) == L"--undock") { checkSingleHost(argv[1], desktop); return; }
        if (std::wstring(argv[2]) == L"--paint") { checkLayoutPaint(argv[1], desktop); return; }
        std::vector<Screen> screens;
        require(EnumDisplayMonitors(nullptr, nullptr, collect, reinterpret_cast<LPARAM>(&screens)) &&
                !screens.empty(), "enumerate desktop monitors");
        for (auto& s : screens)
            std::printf("Monitor at (%ld,%ld), effective DPI %u\n", s.work.left, s.work.top, s.dpi);
        auto first = screens.front();
        auto different = std::find_if(screens.begin() + 1, screens.end(),
                                     [&](const Screen& s) { return s.dpi != first.dpi; });
        if (mixed && different == screens.end()) {
            std::puts("Requires two active monitors with different effective DPI.");
            unavailable = true;
            return;
        }
        auto second = different != screens.end() ? *different : screens.back();
        if (first.monitor == second.monitor)
            first.work.right = second.work.left = (first.work.left + first.work.right) / 2;
        roundTrip(argv[1], desktop, first, second);
        roundTrip(argv[1], desktop, second, first);
    });
    return !status && unavailable ? 77 : status;
}
