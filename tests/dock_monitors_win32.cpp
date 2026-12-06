#include "win32_demo.hpp"
#include "split_layout.hpp"
#include <algorithm>
#include <cmath>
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
void drag(HWND source, POINT start, POINT end) {
    auto send = [&](UINT msg, POINT p) {
        require(ScreenToClient(source, &p), "map desktop to captured window");
        DWORD_PTR result = 0;
        require(SendMessageTimeoutW(source, msg, msg == WM_LBUTTONUP ? 0 : MK_LBUTTON,
                    MAKELPARAM(p.x, p.y), SMTO_ABORTIFHUNG, 3000, &result), "deliver drag input");
    };
    send(WM_LBUTTONDOWN, start);
    GUITHREADINFO input{sizeof(input)};
    require(GetGUIThreadInfo(GetWindowThreadProcessId(source, nullptr), &input) && input.hwndCapture == source,
            "tab captures the pointer");
    send(WM_MOUSEMOVE, end);
    send(WM_LBUTTONUP, end);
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
