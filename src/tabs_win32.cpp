#include "tabs_win32.hpp"
#include "actions_win32.hpp"
#include <commctrl.h>

namespace xn::ui::win32 {
namespace {
LRESULT CALLBACK pageProc(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_HSCROLL: case WM_COMMAND: case WM_NOTIFY: case WM_DRAWITEM:
    case WM_CTLCOLORBTN: case WM_CTLCOLOREDIT: case WM_CTLCOLORSTATIC:
        return SendMessageW(formWindow(window), msg, wp, lp);
    case WM_ERASEBKGND: {
        auto brush = reinterpret_cast<HBRUSH>(SendMessageW(formWindow(window), WM_CTLCOLORDLG, wp,
                                                          reinterpret_cast<LPARAM>(window)));
        RECT r{};
        GetClientRect(window, &r);
        FillRect(reinterpret_cast<HDC>(wp), &r, brush ? brush : GetSysColorBrush(COLOR_BTNFACE));
        return 1;
    }
    }
    return DefWindowProcW(window, msg, wp, lp);
}
}

HWND createPage(HWND parent, const std::wstring& title) {
    static const wchar_t pageClass[] = L"XnWidgets.TabPage";
    static const ATOM atom = [] {
        WNDCLASSW cls{};
        cls.lpfnWndProc = pageProc;
        cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        cls.hInstance = GetModuleHandleW(nullptr);
        cls.lpszClassName = pageClass;
        return RegisterClassW(&cls);
    }();
    if (!atom) return nullptr;
    return CreateWindowExW(WS_EX_CONTROLPARENT, pageClass, title.c_str(), WS_CHILD | WS_CLIPCHILDREN |
        WS_CLIPSIBLINGS, 0, 0, 0, 0, parent, nullptr, GetModuleHandleW(nullptr), nullptr);
}

bool TabPages::create(HWND parent, int nativeId, const Widget& w) {
    INITCOMMONCONTROLSEX init{sizeof(init), ICC_TAB_CLASSES};
    if (!InitCommonControlsEx(&init)) return false;
    HINSTANCE instance = GetModuleHandleW(nullptr);
    DWORD style = WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | TCS_FOCUSONBUTTONDOWN;
    if (!w.children.empty()) style |= WS_VISIBLE | WS_TABSTOP;
    header = CreateWindowExW(0, WC_TABCONTROLW, w.text.empty() ? L"Вкладки" : w.text.c_str(), style,
        0, 0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(nativeId)), instance, nullptr);
    if (!header) return false;
    for (const auto& title : w.options) {
        TCITEMW tab{};
        tab.mask = TCIF_TEXT;
        tab.pszText = const_cast<wchar_t*>(title.c_str());
        if (TabCtrl_InsertItem(header, static_cast<int>(pages.size()), &tab) < 0) return false;
        HWND page = createPage(parent, title);
        if (!page) return false;
        pages.push_back(page);
        if (!w.enabled) EnableWindow(page, FALSE);
    }
    if (!w.enabled) EnableWindow(header, FALSE);
    const bool valid = w.selectedIndex >= 0 && static_cast<size_t>(w.selectedIndex) < pages.size();
    select(valid ? w.selectedIndex : 0);
    return true;
}

int TabPages::selected() const { return TabCtrl_GetCurSel(header); }

void TabPages::select(int index) {
    if (index < 0 || static_cast<size_t>(index) >= pages.size()) return;
    TabCtrl_SetCurSel(header, index);
    showSelection();
}

int TabPages::pageOf(HWND child) const {
    for (size_t i = 0; i < pages.size(); ++i)
        if (pages[i] == child || IsChild(pages[i], child)) return static_cast<int>(i);
    return -1;
}

void TabPages::showSelection() {
    const int active = selected();
    const int focusedPage = pageOf(GetFocus());
    if (focusedPage >= 0 && focusedPage != active) SetFocus(header);
    for (size_t i = 0; i < pages.size(); ++i)
        ShowWindow(pages[i], static_cast<int>(i) == active ? SW_SHOWNA : SW_HIDE);
    InvalidateRect(header, nullptr, FALSE);
}
} // namespace xn::ui::win32
