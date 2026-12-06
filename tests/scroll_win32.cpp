#include "win32_demo.hpp"
#include <commctrl.h>

namespace {
using namespace win32test;

int position(HWND area) { return GetScrollPos(area, SB_VERT); }

bool inside(HWND area, HWND child) {
    RECT r = bounds(child), clip = bounds(area);
    return r.top >= clip.top && r.bottom <= clip.bottom;
}

template<class Condition>
void waitFor(Condition done, const char* message) {
    for (int i = 0; i < 100; ++i) {
        if (done()) return;
        Sleep(10);
    }
    require(false, message);
}

void checkThemeList(HWND form, HWND area, HWND combo, HWND swatch) {
    require(SendMessageW(combo, CB_GETCOUNT, 0, 0) == 4, "four theme choices");
    SendMessageW(form, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(combo), TRUE);
    SendMessageW(combo, WM_KEYDOWN, VK_HOME, 0);
    require(SendMessageW(combo, CB_GETCURSEL, 0, 0) == 0 && !IsWindowEnabled(swatch), "system theme by keyboard");
    PostMessageW(combo, WM_KEYDOWN, VK_F4, 1);
    waitFor([&] { return SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0); }, "F4 opens list");
    SendMessageW(combo, WM_KEYDOWN, VK_END, 0);
    PostMessageW(combo, WM_KEYDOWN, VK_ESCAPE, 1);
    waitFor([&] { return !SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0); }, "Escape closes list");
    require(IsWindow(form) && SendMessageW(combo, CB_GETCURSEL, 0, 0) == 0 && !IsWindowEnabled(swatch),
            "Escape reverts highlight and keeps settings open");

    COMBOBOXINFO info{sizeof(info)};
    require(GetComboBoxInfo(combo, &info), "native combo popup");
    auto arrow = MAKELPARAM((info.rcButton.left + info.rcButton.right) / 2, (info.rcButton.top + info.rcButton.bottom) / 2);
    PostMessageW(combo, WM_LBUTTONDOWN, MK_LBUTTON, arrow);
    PostMessageW(combo, WM_LBUTTONUP, 0, arrow);
    waitFor([&] { return IsWindowVisible(info.hwndList); }, "mouse opens list");
    require(!inside(area, info.hwndList), "popup extends beyond the scrolling pane");
    RECT item{};
    require(SendMessageW(info.hwndList, LB_GETITEMRECT, 3, reinterpret_cast<LPARAM>(&item)) != LB_ERR,
            "custom theme row");
    auto point = MAKELPARAM((item.left + item.right) / 2, (item.top + item.bottom) / 2);
    PostMessageW(info.hwndList, WM_MOUSEMOVE, 0, point);
    PostMessageW(info.hwndList, WM_LBUTTONDOWN, MK_LBUTTON, point);
    PostMessageW(info.hwndList, WM_LBUTTONUP, 0, point);
    waitFor([&] { return !IsWindowVisible(info.hwndList) && IsWindowEnabled(swatch); }, "mouse commits custom theme");
    require(SendMessageW(combo, CB_GETCURSEL, 0, 0) == 3, "custom selection in collapsed field");
}

void checkSettings(const wchar_t* exe, std::wstring& desktop) {
    DemoProcess demo;
    demo.start(exe, desktop);
    HWND form = demo.window(L"#32770");
    HWND tabs = FindWindowExW(form, nullptr, L"SysTabControl32", nullptr);
    HWND general = FindWindowExW(form, nullptr, L"XnWidgets.TabPage", L"Общие");
    HWND appearance = FindWindowExW(form, nullptr, L"XnWidgets.TabPage", L"Оформление");
    require(tabs && general && appearance && IsWindowVisible(general) && !IsWindowVisible(appearance),
            "only General is initially visible");
    HWND area = FindWindowExW(general, nullptr, L"XnWidgets.ScrollArea", nullptr);
    HWND themeArea = FindWindowExW(appearance, nullptr, L"XnWidgets.ScrollArea", nullptr);
    HWND windowGroup = FindWindowExW(area, nullptr, L"Button", L"Окно");
    HWND uiGroup = FindWindowExW(area, nullptr, L"Button", L"Интерфейс");
    require(windowGroup && uiGroup && (GetWindowLongPtrW(windowGroup, GWL_STYLE) & BS_TYPEMASK) == BS_GROUPBOX &&
            (GetWindowLongPtrW(uiGroup, GWL_STYLE) & BS_TYPEMASK) == BS_GROUPBOX, "General has two named groups");
    HWND title = FindWindowExW(windowGroup, nullptr, L"Edit", nullptr);
    HWND slider = FindWindowExW(uiGroup, nullptr, TRACKBAR_CLASSW, nullptr);
    HWND scale = FindWindowExW(uiGroup, nullptr, L"Edit", nullptr);
    HWND toggle = FindWindowExW(windowGroup, nullptr, L"Button", nullptr);
    HWND combo = FindWindowExW(themeArea, nullptr, L"ComboBox", nullptr);
    HWND swatch = FindWindowExW(themeArea, combo, L"Button", nullptr);
    HWND apply = GetDlgItem(form, IDOK), cancel = GetDlgItem(form, IDCANCEL);
    require(area && themeArea && title && scale && toggle && combo && swatch && apply && cancel, "settings controls and pinned actions");
    const auto style = GetWindowLongPtrW(toggle, GWL_STYLE);
    require((style & BS_TYPEMASK) == BS_AUTOCHECKBOX && (style & BS_PUSHLIKE), "topmost is a latching push button");
    HWND status = FindWindowExW(form, nullptr, L"Static", nullptr);
    const auto isTopmost = [&] { return (GetWindowLongPtrW(form, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0; };
    const auto checked = [&] { return SendMessageW(toggle, BM_GETCHECK, 0, 0) == BST_CHECKED; };
    const bool saved = isTopmost();
    require(status && checked() == saved, "toggle reflects the saved window mode");
    SendMessageW(toggle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 8));
    SendMessageW(toggle, WM_LBUTTONUP, 0, MAKELPARAM(8, 8));
    require(checked() != saved && isTopmost() == saved && SendMessageW(status, WM_GETTEXTLENGTH, 0, 0) > 0,
            "mouse toggles the draft without changing the window mode");
    PostMessageW(toggle, WM_KEYDOWN, VK_SPACE, 1);
    PostMessageW(toggle, WM_KEYUP, VK_SPACE, 1);
    waitFor([&] { return checked() == saved && SendMessageW(status, WM_GETTEXTLENGTH, 0, 0) == 0; },
            "Space restores the saved selection and clears pending changes");
    RECT start = bounds(form);
    require(slider && GetNextDlgTabItem(form, title, FALSE) == toggle &&
            GetNextDlgTabItem(form, toggle, FALSE) == slider && GetNextDlgTabItem(form, slider, FALSE) == scale,
            "Tab skips frames and crosses the group boundary");
    SendMessageW(scale, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"112,5"));
    require(SendMessageW(slider, TBM_GETPOS, 0, 0) == 113, "fractional input updates the slider");
    HWND plus = FindWindowExW(scale, nullptr, L"Button", L"+");
    HWND minus = FindWindowExW(scale, nullptr, L"Button", L"−");
    require(plus && minus && IsWindowVisible(plus) && IsWindowVisible(minus), "visible scale step buttons");
    SendMessageW(plus, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(4, 4));
    SendMessageW(plus, WM_LBUTTONUP, 0, MAKELPARAM(4, 4));
    wchar_t percent[16]{};
    SendMessageW(scale, WM_GETTEXT, 16, reinterpret_cast<LPARAM>(percent));
    require(std::wstring(percent) == L"113,5" && SendMessageW(slider, TBM_GETPOS, 0, 0) == 114,
            "click steps the exact draft and moves the slider");
    PostMessageW(scale, WM_KEYDOWN, VK_DOWN, 1);
    PostMessageW(scale, WM_KEYUP, VK_DOWN, 1);
    waitFor([&] { return SendMessageW(slider, TBM_GETPOS, 0, 0) == 113; }, "Down steps in the focused edit");
    SendMessageW(slider, WM_KEYDOWN, VK_END, 0);
    SendMessageW(scale, WM_GETTEXT, 16, reinterpret_cast<LPARAM>(percent));
    require(std::wstring(percent) == L"150" && !IsWindowEnabled(plus) && IsWindowEnabled(minus),
            "slider updates the field and disables plus at the upper bound");
    SendMessageW(slider, WM_KEYDOWN, VK_HOME, 0);
    require(!IsWindowEnabled(minus) && IsWindowEnabled(plus), "minus is disabled at the lower bound");
    SendMessageW(slider, WM_KEYDOWN, VK_RIGHT, 0);
    SendMessageW(scale, WM_GETTEXT, 16, reinterpret_cast<LPARAM>(percent));
    require(std::wstring(percent) == L"76" && bounds(form).right == start.right, "one-point step waits for Apply");
    const int shrink = bounds(area).bottom - bounds(title).bottom - 4;
    SetWindowPos(form, nullptr, 0, 0, start.right - start.left, start.bottom - start.top - shrink,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    require(GetWindowLongPtrW(area, GWL_STYLE) & WS_VSCROLL, "initial form overflows");
    SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_PAGE};
    GetScrollInfo(area, SB_VERT, &info);
    const int limit = info.nMax - static_cast<int>(info.nPage) + 1;
    require(limit > 0 && position(area) == 0 && inside(area, title) && !inside(area, scale), "initial viewport");

    SendMessageW(title, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"Проверка прокрутки"));
    RECT field = bounds(title), footer = bounds(apply);
    UINT lines = 3;
    SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    SendMessageW(title, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA),
                 MAKELPARAM((field.left + field.right) / 2, (field.top + field.bottom) / 2));
    require(!lines || position(area) > 0, "wheel over an edit scrolls the viewport");
    SendMessageW(area, WM_VSCROLL, SB_BOTTOM, 0);
    require(position(area) == limit && inside(area, scale) && bounds(title).top == field.top - limit,
            "scroll to end without squeezing fields");
    require(bounds(apply).top == footer.top, "footer stays fixed while fields move");
    SendMessageW(slider, WM_KEYDOWN, VK_NEXT, 0);
    require(position(area) == limit && SendMessageW(slider, TBM_GETPOS, 0, 0) > 76,
            "Page Down on slider moves its thumb within a scroll area");
    SendMessageW(scale, WM_KEYDOWN, VK_PRIOR, 0);
    require(position(area) < limit, "Page Up from a child");

    SendMessageW(form, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(tabs), TRUE);
    PostMessageW(tabs, WM_KEYDOWN, VK_RIGHT, 1);
    waitFor([&] { return IsWindowVisible(appearance) && !IsWindowVisible(general); }, "arrow selects Appearance");
    checkThemeList(form, themeArea, combo, swatch);
    PostMessageW(combo, WM_KEYDOWN, VK_TAB, 1);
    GUITHREADINFO state{sizeof(state)};
    for (int i = 0; i < 50; ++i) {
        GetGUIThreadInfo(GetWindowThreadProcessId(form, nullptr), &state);
        if (state.hwndFocus == swatch) break;
        Sleep(10);
    }
    require(state.hwndFocus == swatch && inside(themeArea, swatch), "Tab reveals the newly focused control");
    SendMessageW(tabs, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 10));
    SendMessageW(tabs, WM_LBUTTONUP, 0, MAKELPARAM(8, 10));
    wchar_t draft[32]{};
    SendMessageW(title, WM_GETTEXT, 32, reinterpret_cast<LPARAM>(draft));
    require(IsWindowVisible(general) && !IsWindowVisible(appearance) && std::wstring(draft) == L"Проверка прокрутки",
            "clicking General keeps the draft");
    SendMessageW(tabs, WM_KEYDOWN, VK_RIGHT, 1);
    require(IsWindowVisible(appearance) && SendMessageW(combo, CB_GETCURSEL, 0, 0) == 3 && IsWindowEnabled(swatch),
            "Appearance retains custom theme");

    // Failed validation calls the public FormView::focus API without persisting any settings.
    SendMessageW(title, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L""));
    SendMessageW(apply, BM_CLICK, 0, 0);
    GetGUIThreadInfo(GetWindowThreadProcessId(form, nullptr), &state);
    require(state.hwndFocus == title && IsWindowVisible(general) && !IsWindowVisible(appearance) && inside(area, title),
            "validation switches pages and brings input back into view");
    SendMessageW(title, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"Черновик"));
    RECT frame = bounds(form);
    SetWindowPos(form, nullptr, 0, 0, frame.right - frame.left, frame.bottom - frame.top + limit + 40,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    require(!(GetWindowLongPtrW(area, GWL_STYLE) & WS_VSCROLL) && position(area) == 0 &&
            inside(area, scale) && inside(area, title), "scrollbar disappears and offset clamps on resize");
    SetWindowPos(form, nullptr, 0, 0, frame.right - frame.left, frame.bottom - frame.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    wchar_t text[32]{};
    SendMessageW(title, WM_GETTEXT, 32, reinterpret_cast<LPARAM>(text));
    require((GetWindowLongPtrW(area, GWL_STYLE) & WS_VSCROLL) && std::wstring(text) == L"Черновик",
            "shrinking restores scrolling and retains edits");
    SendMessageW(cancel, BM_CLICK, 0, 0);
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 1;
    return win32test::onDesktop([&](std::wstring& name) { checkSettings(argv[1], name); });
}
