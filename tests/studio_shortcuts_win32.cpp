#include "win32_demo.hpp"
#include <commctrl.h>

int runExample();

namespace {
HWND host, field;
bool passed;
int stage;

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

bool chord(wchar_t key) {
    BYTE keys[256]{};
    keys[VK_CONTROL] = keys[VK_LCONTROL] = 0x80;
    return SetKeyboardState(keys) && PostMessageW(field, WM_KEYDOWN, key, 1);
}

bool step() {
    BYTE keys[256]{};
    SetKeyboardState(keys);
    HWND dialog = FindWindowW(L"#32770", L"Command Palette");
    if (stage == 1) {
        if (!contains(host, L"t 303") || !contains(field, L"t") || GetFocus() != field) return false;
        SetWindowTextW(field, L"Oak");
        SendMessageW(field, EM_SETSEL, 1, 1);
        return chord('P');
    }
    if (stage == 3) {
        if (dialog || GetFocus() != field || !contains(host,L"t 303") ||
            SendMessageW(field, EM_GETSEL, 0, 0) != MAKELONG(1,1)) return false;
        SendMessageW(field, WM_CHAR, 'X', 1);
        if (!contains(field, L"OXak")) return false;
        SetWindowTextW(field, L"");
        return chord('P');
    }
    if (stage == 5) return !dialog && contains(host,L"Texture 304") && chord('P');
    if (stage == 7) {
        passed = !dialog && contains(host,L"Texture 305");
        return false;
    }
    if (!dialog) return false;
    HWND search = FindWindowExW(dialog, nullptr, L"Edit", nullptr);
    HWND list = FindWindowExW(dialog, nullptr, WC_LISTVIEWW, nullptr);
    if (!search || !list || GetFocus() != search) return false;
    if (stage == 2) {
        SetWindowTextW(search,L"no_such_action");
        if (ListView_GetItemCount(list) || IsWindowEnabled(GetDlgItem(dialog, IDOK))) return false;
        return PostMessageW(search,WM_KEYDOWN,VK_ESCAPE,1);
    }
    SetWindowTextW(search,stage == 4 ? L"тЕкСтУр" : L"New Asset");
    if (ListView_GetItemCount(list) != (stage == 4 ? 1 : 2)) return false;
    if (stage == 6) {
        for (auto k : {VK_DOWN,VK_UP,VK_DOWN}) PostMessageW(search,WM_KEYDOWN,k,1);
    }
    return PostMessageW(search,WM_KEYDOWN,VK_RETURN,1);
}

void CALLBACK tick(HWND, UINT, UINT_PTR timer, DWORD) {
    if (!host) {
        host = FindWindowW(L"XnWidgets.Workspace", nullptr);
        if (!host) return;
        if (check()) { ++stage; return; }
    } else if (step()) { ++stage; return; }
    if (!passed) std::fprintf(stderr, "Studio keyboard test failed at stage %d\n", stage);
    KillTimer(nullptr, timer);
    if (auto dialog = FindWindowW(L"#32770", L"Command Palette")) SendMessageW(dialog, WM_CLOSE, 0, 0);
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
        win32test::require(!result && passed, "floating toolbar, shortcuts, palette navigation and caret restoration");
    });
}
