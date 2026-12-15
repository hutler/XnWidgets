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
    HWND target=IsWindowEnabled(field) ? field : GetAncestor(field,GA_ROOT);
    return SetKeyboardState(keys) && PostMessageW(target, WM_KEYDOWN, key, 1);
}

bool documentState(int doc, bool large) {
    auto form=GetParent(field);
    auto floating=GetAncestor(form,GA_ROOT);
    auto toolbar=FindWindowExW(form,nullptr,L"ToolbarWindow32",nullptr);
    auto texture=FindWindowExW(toolbar,nullptr,L"Button",L"Texture");
    auto size=FindWindowExW(toolbar,nullptr,L"Button",large ? L"\u2713 Large Tiles" : L"Large Tiles");
    if (!texture || !size || bool(IsWindowEnabled(texture))!=(doc==1) ||
        bool(IsWindowEnabled(size))!=(doc!=0) || bool(IsWindowEnabled(field))!=(doc==1)) return false;
    auto documents=FindWindowExW(form,toolbar,L"ToolbarWindow32",nullptr);
    if (!documents) return false;
    auto workshop=FindWindowExW(documents,nullptr,L"Button",doc==1 ? L"\u2713 Workshop" : L"Workshop");
    auto reference=FindWindowExW(documents,nullptr,L"Button",doc==2 ? L"\u2713 Reference (read-only)" : L"Reference (read-only)");
    auto close=FindWindowExW(documents,nullptr,L"Button",L"Close Document");
    if (!workshop || !reference || !close || bool(IsWindowEnabled(close))!=(doc!=0)) return false;
    auto area=win32test::bounds(form), last=win32test::bounds(close);
    if (last.bottom>area.bottom || last.right>area.right || last.bottom<=last.top) return false;
    for (auto window:{host,floating}) {
        auto bar=GetMenu(window);
        auto file=GetSubMenu(bar,0), assets=GetSubMenu(file,0), tools=GetSubMenu(bar,2);
        for (auto popup:{file,assets,tools}) SendMessageW(window,WM_INITMENUPOPUP,reinterpret_cast<WPARAM>(popup),0);
        auto flags=[](HMENU menu,int index,UINT mask){return (GetMenuState(menu,index,MF_BYPOSITION)&mask)!=0;};
        if (flags(file,2,MF_CHECKED)!=(doc==1) || flags(file,3,MF_CHECKED)!=(doc==2) ||
            flags(file,4,MF_GRAYED)!=(doc==0) || flags(assets,1,MF_GRAYED)!=(doc!=1) ||
            flags(tools,0,MF_GRAYED)!=(doc==0) || flags(tools,0,MF_CHECKED)!=large) return false;
    }
    return true;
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
        auto floating=GetAncestor(field,GA_ROOT);
        int dpi=GetDpiForWindow(floating);
        SetWindowPos(floating,nullptr,0,0,MulDiv(700,dpi,96),MulDiv(400,dpi,96),
                     SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        if (dialog || !contains(host,L"Texture 305") || !documentState(1,false)) return false;
        SetWindowTextW(field,L"Pine");
        return chord('2');
    }
    if (stage == 8) {
        if (!contains(host,L"Reference") || !documentState(2,true)) return false;
        // A stale menu selection, a disabled toolbar button and Ctrl+T must all be harmless.
        auto assets=GetSubMenu(GetSubMenu(GetMenu(host),0),0);
        SendMessageW(host,WM_MENUCOMMAND,1,reinterpret_cast<LPARAM>(assets));
        auto toolbar=FindWindowExW(GetParent(field),nullptr,L"ToolbarWindow32",nullptr);
        SendMessageW(FindWindowExW(toolbar,nullptr,L"Button",L"Texture"),BM_CLICK,0,0);
        return chord('T');
    }
    if (stage == 9) return contains(host,L"Reference") && chord('L');
    if (stage == 10) {
        if (!contains(host,L"Small tiles") || !documentState(2,false)) return false;
        auto toolbar=FindWindowExW(GetParent(field),nullptr,L"ToolbarWindow32",nullptr);
        SendMessageW(FindWindowExW(toolbar,nullptr,L"Button",L"Large Tiles"),BM_CLICK,0,0);
        if (!documentState(2,true)) return false;
        SendMessageW(host,WM_MENUCOMMAND,4,reinterpret_cast<LPARAM>(GetSubMenu(GetMenu(host),0)));
        return contains(host,L"No document") && documentState(0,false) && chord('L');
    }
    if (stage == 11) return contains(host,L"No document") && chord('1');
    if (stage == 12) {
        if (!documentState(1,false) || !contains(field,L"Pine")) return false;
        auto form=GetParent(field);
        auto toolbar=FindWindowExW(form,nullptr,L"ToolbarWindow32",nullptr);
        auto documents=FindWindowExW(form,toolbar,L"ToolbarWindow32",nullptr);
        SendMessageW(FindWindowExW(documents,nullptr,L"Button",L"Reference (read-only)"),BM_CLICK,0,0);
        if (!documentState(2,true)) return false;
        SendMessageW(FindWindowExW(documents,nullptr,L"Button",L"Workshop"),BM_CLICK,0,0);
        return documentState(1,false) && chord('T');
    }
    if (stage == 13) {
        passed=contains(host,L"Pine 306");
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
    auto file = GetSubMenu(GetMenu(host), 0);
    PostMessageW(host, WM_MENUCOMMAND, GetMenuItemCount(file)-1, reinterpret_cast<LPARAM>(file));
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
