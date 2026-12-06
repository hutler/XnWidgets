#include "win32_demo.hpp"
#include <cmath>

namespace {
using namespace win32test;
void mouse(HWND w, UINT msg, POINT screen) {
    ScreenToClient(w, &screen);
    DWORD_PTR result;
    require(SendMessageTimeoutW(w, msg, msg == WM_LBUTTONUP ? 0 : MK_LBUTTON, MAKELPARAM(screen.x, screen.y),
                                SMTO_ABORTIFHUNG, 3000, &result), "deliver pointer input");
}

POINT center(HWND w) {
    const RECT r = bounds(w);
    return {(r.left + r.right) / 2, (r.top + r.bottom) / 2};
}

void drag(HWND w, LONG dx, LONG dy, bool release = true) {
    POINT p = center(w);
    mouse(w, WM_LBUTTONDOWN, p);
    p.x += dx;
    p.y += dy;
    mouse(w, WM_MOUSEMOVE, p);
    if (release) mouse(w, WM_LBUTTONUP, p);
}

void checkForm(const wchar_t* exe, std::wstring& desk) {
    DemoProcess demo;
    demo.start(exe, desk);
    HWND form = demo.window(L"#32770");
    HWND across = FindWindowExW(form, nullptr, L"XnWidgets.Splitter", nullptr);
    HWND down = FindWindowExW(form, across, L"XnWidgets.Splitter", nullptr);
    const auto start = bounds(across), upper = bounds(down);
    require(start.bottom - start.top > start.right - start.left && upper.right - upper.left > upper.bottom - upper.top,
            "both handle orientations");
    HWND name = FindWindowExW(form, nullptr, L"Edit", nullptr);
    require(SendMessageW(name, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"Тест")) != 0, "edit sample field");
    const auto field = bounds(name);
    drag(across, 35, 0);
    require(std::abs(bounds(across).left - start.left - 35) <= 1 &&
            std::abs(bounds(name).right - field.right - 35) <= 1, "mouse resizes child controls live");
    require(bounds(down).top == upper.top, "nested ratio is independent");
    drag(down, 0, -25, false);
    require(std::abs(bounds(down).top - upper.top + 25) <= 1, "vertical drag");
    PostMessageW(down, WM_KEYDOWN, VK_ESCAPE, 1);
    for (int i = 0; i < 50 && bounds(down).top != upper.top; ++i) Sleep(10);
    require(bounds(down).top == upper.top && IsWindow(form), "Escape cancels drag and keeps dialog open");
    drag(down, 0, 25, false);
    SendMessageW(down, WM_CANCELMODE, 0, 0);
    require(bounds(down).top == upper.top, "capture cancellation restores original position");
    SendMessageW(down, WM_KEYDOWN, VK_DOWN, 0);
    require(bounds(down).top > upper.top, "keyboard adjusts splitter");
    drag(across, -2500, 0);
    const auto dpi = GetDpiForWindow(form);
    require(std::abs(bounds(name).right - field.left - MulDiv(145, dpi, 96)) <= 1, "left pane minimum");
    drag(across, 2500, 0);
    require(bounds(down).right - bounds(down).left >= MulDiv(190, dpi, 96) - 1, "right pane minimum");
    HWND reset = FindWindowExW(form, nullptr, L"Button", L"Сбросить размеры");
    require(reset, "reset action");
    SendMessageW(reset, BM_CLICK, 0, 0);
    require(bounds(across).left == start.left && bounds(down).top == upper.top, "programmatic ratio reset");
    drag(across, 40, 0);
    const LONG before = bounds(across).left;
    const double ratio = double(bounds(name).right - field.left) /
        (bounds(name).right - field.left + bounds(down).right - bounds(down).left);
    RECT formRect = bounds(form);
    SetWindowPos(form, nullptr, 0, 0, formRect.right - formRect.left + 120, formRect.bottom - formRect.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    require(std::abs(bounds(across).left - before - 120 * ratio) <= 2, "user ratio survives form resize");
    RECT suggested = bounds(form);
    suggested.right += 60;
    SendMessageW(form, WM_DPICHANGED, MAKELONG(96, 96), reinterpret_cast<LPARAM>(&suggested));
    const RECT scaledBar = bounds(across);
    require(scaledBar.left == bounds(name).right && scaledBar.right - scaledBar.left == 10,
            "divider shares its pane boundary and rescales hit target at 96 DPI");
    const LONG afterDpi = bounds(across).left;
    drag(across, 16, 0);
    require(std::abs(bounds(across).left - afterDpi - 16) <= 1, "drag uses current DPI after scale change");
    wchar_t text[32]{};
    SendMessageW(name, WM_GETTEXT, 32, reinterpret_cast<LPARAM>(text));
    require(std::wstring(text) == L"Тест", "edited content retained across relayout");
    SendMessageW(form, WM_CLOSE, 0, 0);
}

void checkDock(const wchar_t* exe, std::wstring& desk) {
    DemoProcess demo;
    demo.start(exe, desk);
    HWND scene = demo.window(L"XnWidgets.Workspace", L"Сцена — XnWidgets");
    HWND inspector = demo.window(L"XnWidgets.Workspace", L"Инспектор — XnWidgets");
    SetWindowPos(scene, nullptr, 10, 10, 500, 400, SWP_NOZORDER);
    SetWindowPos(inspector, nullptr, 530, 10, 380, 400, SWP_NOZORDER);
    POINT tab{20, 12};
    ClientToScreen(inspector, &tab);
    RECT client; GetClientRect(scene, &client);
    POINT target{client.right - 6, client.bottom / 2};
    ClientToScreen(scene, &target);
    mouse(inspector, WM_LBUTTONDOWN, tab);
    mouse(inspector, WM_MOUSEMOVE, target);
    mouse(inspector, WM_LBUTTONUP, target);
    HWND bar = FindWindowExW(scene, nullptr, L"XnWidgets.Splitter", nullptr);
    require(!IsWindow(inspector) && bar, "edge docking creates the reusable splitter");
    const auto original = bounds(bar);
    drag(bar, 40, 0);
    require(std::abs(bounds(bar).left - original.left - 40) <= 2, "dock uses same live handle");
    SendMessageW(scene, WM_CLOSE, 0, 0);
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) return 1;
    return win32test::onDesktop([&](std::wstring& name) { checkForm(argv[1], name); checkDock(argv[2], name); });
}
