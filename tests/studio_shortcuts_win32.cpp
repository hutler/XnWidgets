#include "win32_demo.hpp"

int runExample();

namespace {
HWND host, field;
bool passed;
unsigned ticks;

bool contains(HWND item, const wchar_t* text) {
    wchar_t buffer[256]{};
    return GetWindowTextW(item, buffer, 256) && wcsstr(buffer, text);
}

bool check() {
    auto form = FindWindowExW(host, nullptr, L"#32770", L"Content Browser");
    auto bar = GetMenu(host);
    auto file = GetSubMenu(bar, 0);
    SendMessageW(host, WM_MENUCOMMAND, 1, reinterpret_cast<LPARAM>(GetSubMenu(file, 0)));
    if (!contains(host, L"Texture 301")) return false;
    SendMessageW(host, WM_MENUCOMMAND, 1, reinterpret_cast<LPARAM>(GetSubMenu(bar, 2)));
    auto floating = GetAncestor(form, GA_ROOT);
    if (!floating || floating == host) return false;
    auto toolbar = FindWindowExW(form, nullptr, L"ToolbarWindow32", nullptr);
    auto button = FindWindowExW(toolbar, nullptr, L"Button", L"Texture");
    field = FindWindowExW(form, nullptr, L"Edit", nullptr);
    if (!toolbar || !button || !field || !IsWindowVisible(field)) return false;
    SendMessageW(button, BM_CLICK, 0, 0);
    if (!contains(floating, L"Texture 302")) return false;
    SetActiveWindow(floating);
    SetFocus(field);
    SendMessageW(field, WM_CHAR, 't', 1);
    BYTE keys[256]{};
    keys[VK_CONTROL] = keys[VK_LCONTROL] = 0x80;
    return GetFocus() == field && SetKeyboardState(keys) && PostMessageW(field, WM_KEYDOWN, 'T', 1);
}

void CALLBACK tick(HWND, UINT, UINT_PTR timer, DWORD) {
    if (!host) {
        host = FindWindowW(L"XnWidgets.Workspace", nullptr);
        if (!host || check()) return;
    } else {
        passed = contains(host, L"t 303") && contains(field, L"t") && GetFocus() == field;
        if (!passed && ++ticks < 25) return;
    }
    KillTimer(nullptr, timer);
    // Closing just one host merges its tabs. File > Quit exits the whole workspace.
    PostMessageW(host, WM_MENUCOMMAND, 2, reinterpret_cast<LPARAM>(GetSubMenu(GetMenu(host), 0)));
}
}

int main() {
    return win32test::onDesktop([](std::wstring&) {
        BYTE before[256]{};
        GetKeyboardState(before);
        auto timer = SetTimer(nullptr, 0, 60, tick);
        win32test::require(timer != 0, "start timer");
        auto result = runExample();
        KillTimer(nullptr, timer);
        SetKeyboardState(before);
        win32test::require(!result && passed, "File, floating toolbar and Ctrl+T from text input");
    });
}
