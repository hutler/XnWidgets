#include "win32_demo.hpp"
#include <commctrl.h>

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
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 1;
    return win32test::onDesktop([&](std::wstring& desktop) { check(argv[1], desktop); });
}
