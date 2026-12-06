#include "scroll_win32.hpp"
#include "actions_win32.hpp"

#include <commctrl.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace xn::ui::win32 {

bool ScrollArea::create(HWND parent, int id, const wchar_t* name, ScrollArea* outer, Layout layout) {
    static const wchar_t className[] = L"XnWidgets.ScrollArea";
    static const ATOM atom = [] {
        WNDCLASSW cls{};
        cls.lpfnWndProc = procedure;
        cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        cls.hInstance = GetModuleHandleW(nullptr);
        cls.lpszClassName = className;
        return RegisterClassW(&cls);
    }();
    if (!atom) return false;
    outer_ = outer;
    layout_ = std::move(layout);
    return CreateWindowExW(WS_EX_CONTROLPARENT, className, name,
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_VSCROLL, 0, 0, 0, 0,
        parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), this) != nullptr;
}

bool ScrollArea::watchChild(HWND child, bool handlesPageKeys, bool handlesWheel) {
    return SetWindowSubclass(child, childProcedure, unsigned(handlesPageKeys) | (unsigned(handlesWheel) << 1),
                             reinterpret_cast<DWORD_PTR>(this)) != FALSE;
}

static bool hasTabStop(HWND parent) {
    for (HWND child = GetTopWindow(parent); child; child = GetWindow(child, GW_HWNDNEXT)) {
        const auto style = GetWindowLongPtrW(child, GWL_STYLE);
        if (!(style & WS_VISIBLE) || !IsWindowEnabled(child)) continue;
        if (style & WS_TABSTOP) return true;
        if ((GetWindowLongPtrW(child, GWL_EXSTYLE) & WS_EX_CONTROLPARENT) && hasTabStop(child)) return true;
    }
    return false;
}

void ScrollArea::updateTabStop() {
    // Let Tab enter the children, or focus the pane itself when it has no enabled tab stops.
    const bool enterChildren = hasTabStop(window_);
    const auto style = GetWindowLongPtrW(window_, GWL_STYLE), ex = GetWindowLongPtrW(window_, GWL_EXSTYLE);
    if (enterChildren != bool(ex & WS_EX_CONTROLPARENT))
        SetWindowLongPtrW(window_, GWL_EXSTYLE, enterChildren ? ex | WS_EX_CONTROLPARENT : ex & ~WS_EX_CONTROLPARENT);
    if (enterChildren == bool(style & WS_TABSTOP))
        SetWindowLongPtrW(window_, GWL_STYLE, enterChildren ? style & ~WS_TABSTOP : style | WS_TABSTOP);
}

void ScrollArea::setBackground(COLORREF color) {
    background_ = color;
    InvalidateRect(window_, nullptr, TRUE);
}

int ScrollArea::line() const { return std::max(1, static_cast<int>(std::lround(16 * scale_))); }

void ScrollArea::arrange(int x, int y, int width, int height, int contentHeight, double scale) {
    page_ = height;
    maximum_ = std::max(0, contentHeight - height);
    offset_ = std::clamp(static_cast<int>(std::lround(offset_ * scale / scale_)), 0, maximum_);
    scale_ = scale;
    SetWindowPos(window_, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
    SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS};
    info.nMax = std::max(0, contentHeight - 1);
    info.nPage = std::max(1, height);
    info.nPos = offset_;
    SetScrollInfo(window_, SB_VERT, &info, TRUE);
    layoutContent();
}

void ScrollArea::layoutContent() {
    RECT client{};
    GetClientRect(window_, &client);
    layout_(client.right, page_ + maximum_, offset_);
}

void ScrollArea::moveTo(int position) {
    position = std::clamp(position, 0, maximum_);
    if (position == offset_) return;
    offset_ = position;
    SetScrollPos(window_, SB_VERT, offset_, TRUE);
    layoutContent();
}

void ScrollArea::reveal(HWND child) {
    RECT r{};
    GetWindowRect(child, &r);
    MapWindowPoints(nullptr, window_, reinterpret_cast<POINT*>(&r), 2);
    if (r.top < 0) moveTo(offset_ + r.top);
    else if (r.bottom > page_) moveTo(offset_ + std::min<LONG>(r.top, r.bottom - page_));
    if (outer_) outer_->reveal(child);
}

bool ScrollArea::wheel(int delta) {
    if ((delta > 0 && offset_ == 0) || (delta < 0 && offset_ == maximum_)) {
        wheelRemainder_ = 0;
        return outer_ && outer_->wheel(delta);
    }
    UINT lines = 3;
    SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    const int step = lines == WHEEL_PAGESCROLL ? page_ :
        static_cast<int>(std::min<long long>(page_, static_cast<long long>(lines) * line()));
    // Keep fractions of a pixel from precision wheels between messages.
    const auto distance = static_cast<long long>(delta) * step + wheelRemainder_;
    wheelRemainder_ = static_cast<int>(distance % WHEEL_DELTA);
    moveTo(static_cast<int>(std::clamp<long long>(offset_ - distance / WHEEL_DELTA, 0, maximum_)));
    return true;
}

void ScrollArea::scroll(UINT command) {
    switch (command) {
    case SB_TOP: moveTo(0); break;
    case SB_BOTTOM: moveTo(maximum_); break;
    case SB_LINEUP: moveTo(offset_ - line()); break;
    case SB_LINEDOWN: moveTo(offset_ + line()); break;
    case SB_PAGEUP: moveTo(offset_ - page_); break;
    case SB_PAGEDOWN: moveTo(offset_ + page_); break;
    case SB_THUMBTRACK: case SB_THUMBPOSITION: {
        SCROLLINFO info{sizeof(info), SIF_TRACKPOS};
        if (GetScrollInfo(window_, SB_VERT, &info)) moveTo(info.nTrackPos);
        break;
    }
    }
}

LRESULT CALLBACK ScrollArea::childProcedure(HWND w, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    auto& area = *reinterpret_cast<ScrollArea*>(data);
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(w, childProcedure, id);
    if (msg == WM_SETFOCUS) area.reveal(w);
    if (msg == WM_MOUSEWHEEL && !(id & 2)) {
        COMBOBOXINFO info{sizeof(info)};
        if (!GetComboBoxInfo(w, &info) || !SendMessageW(w, CB_GETDROPPEDSTATE, 0, 0))
            return DefWindowProcW(w, msg, wp, lp);
    }
    const bool handlesPageKeys = (id & 1) != 0;
    if (!handlesPageKeys && msg == WM_KEYDOWN && (wp == VK_PRIOR || wp == VK_NEXT)) {
        area.scroll(wp == VK_PRIOR ? SB_PAGEUP : SB_PAGEDOWN);
        return 0;
    }
    return DefSubclassProc(w, msg, wp, lp);
}

LRESULT CALLBACK ScrollArea::procedure(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto* a = reinterpret_cast<ScrollArea*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        a = static_cast<ScrollArea*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        a->window_ = w;
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(a));
    }
    if (!a) return DefWindowProcW(w, msg, wp, lp);
    switch (msg) {
    case WM_HSCROLL: case WM_DRAWITEM: case WM_NOTIFY: case WM_COMMAND:
    case WM_CTLCOLORBTN: case WM_CTLCOLOREDIT: case WM_CTLCOLORSTATIC:
        return SendMessageW(formWindow(w), msg, wp, lp);
    case WM_ERASEBKGND: {
        HDC dc = reinterpret_cast<HDC>(wp);
        RECT r{};
        GetClientRect(w, &r);
        auto old = SetDCBrushColor(dc, a->background_);
        FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SetDCBrushColor(dc, old);
        return 1;
    }
    case WM_VSCROLL: a->scroll(LOWORD(wp)); return 0;
    case WM_LBUTTONDOWN: SetFocus(w); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        if (GetFocus() == w && !(SendMessageW(w, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) {
            RECT r{};
            GetClientRect(w, &r);
            DrawFocusRect(dc, &r);
        }
        EndPaint(w, &ps);
        return 0;
    }
    case WM_SETFOCUS:
        if (a->outer_) a->outer_->reveal(w);
        [[fallthrough]];
    case WM_KILLFOCUS: case WM_UPDATEUISTATE:
        InvalidateRect(w, nullptr, TRUE);
        break;
    case WM_GETDLGCODE: return DLGC_WANTARROWS;
    case WM_KEYDOWN:
        switch (wp) {
        case VK_UP: a->scroll(SB_LINEUP); return 0;
        case VK_DOWN: a->scroll(SB_LINEDOWN); return 0;
        case VK_PRIOR: a->scroll(SB_PAGEUP); return 0;
        case VK_NEXT: a->scroll(SB_PAGEDOWN); return 0;
        case VK_HOME: a->scroll(SB_TOP); return 0;
        case VK_END: a->scroll(SB_BOTTOM); return 0;
        }
        break;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

} // namespace xn::ui::win32
