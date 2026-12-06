#include "divider_win32.hpp"

#include <windowsx.h>
#include <utility>

namespace xn::ui::win32 {

Divider::~Divider() {
    dragging_ = false;
    if (window_) DestroyWindow(window_);
}

bool Divider::create(HWND parent, int controlId, const wchar_t* name, Resize resize) {
    static const wchar_t className[] = L"XnWidgets.Splitter";
    static const ATOM atom = [] {
        WNDCLASSW cls{};
        cls.lpfnWndProc = procedure;
        cls.hInstance = GetModuleHandleW(nullptr);
        cls.lpszClassName = className;
        return RegisterClassW(&cls);
    }();
    if (!atom) return false;
    resize_ = std::move(resize);
    return CreateWindowExW(0, className, name, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_GROUP,
        0, 0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(controlId)),
        GetModuleHandleW(nullptr), this) != nullptr;
}

void Divider::arrange(RECT bounds, Axis axis, SplitRange range, double ratio, double pixelsPerUnit) {
    axis_ = axis;
    range_ = range;
    ratio_ = normalizedRatio(ratio);
    pixelsPerUnit_ = pixelsPerUnit;
    const int first = range.first(ratio_);
    const int start = static_cast<int>(std::lround(first * pixelsPerUnit));
    const int end = static_cast<int>(std::lround((first + range.handle) * pixelsPerUnit));
    if (axis == Axis::horizontal) {
        origin_ = bounds.left;
        bounds.left = origin_ + start;
        bounds.right = origin_ + end;
    } else {
        origin_ = bounds.top;
        bounds.top = origin_ + start;
        bounds.bottom = origin_ + end;
    }
    SetWindowPos(window_, nullptr, bounds.left, bounds.top, bounds.right - bounds.left,
                 bounds.bottom - bounds.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
}

void Divider::setAppearance(const Appearance& appearance, const Theme& theme, std::shared_ptr<const ControlStyle> style) {
    appearance_ = appearance;
    const auto rule = theme.controls.find(Type::splitter);
    typeStyle_ = rule == theme.controls.end() ? ControlStyle{} : rule->second;
    style_ = std::move(style);
    InvalidateRect(window_, nullptr, FALSE);
}

int Divider::pointer(LPARAM lp) const {
    POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    MapWindowPoints(window_, GetParent(window_), &p, 1);
    const int coordinate = axis_ == Axis::horizontal ? p.x : p.y;
    return static_cast<int>(std::lround((coordinate - origin_) / pixelsPerUnit_));
}

void Divider::move(int position) {
    const double next = range_.moved(position, ratio_);
    if (next != ratio_) resize_(next);
}

void Divider::finish(bool restore) {
    if (!dragging_) return;
    dragging_ = false;
    if (GetCapture() == window_) ReleaseCapture();
    InvalidateRect(window_, nullptr, FALSE);
    if (restore && ratio_ != original_) resize_(original_);
}

void Divider::paint(HDC dc) const {
    ControlState state;
    state.hover = hover_;
    state.pressed = dragging_;
    state.focused = GetFocus() == window_;
    state.disabled = !IsWindowEnabled(window_);
    const auto& a = appearance_;
    const auto c = controlPaint(a.colors, Type::splitter, a.highContrast ? nullptr : &typeStyle_,
                                a.highContrast ? nullptr : style_.get(), state);
    RECT r{};
    GetClientRect(window_, &r);
    auto fill = [&](RECT rect, Color color) {
        SetDCBrushColor(dc, native(color));
        FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    };
    const int saved = SaveDC(dc);
    fill(r, c.background);
    const bool across = axis_ == Axis::horizontal;
    const int thickness = across ? r.right : r.bottom;
    const int length = across ? r.bottom : r.right;
    const int mid = thickness / 2;
    const int line = std::max(1, thickness / 8);
    const int grip = std::min(length / 2, thickness * 2);
    auto strip = [&](int a0, int a1, int b0, int b1, Color color) {
        fill(across ? RECT{a0,b0,a1,b1} : RECT{b0,a0,b1,a1}, color);
    };
    strip(mid, mid + line, 0, length, c.border);
    const bool highlighted = !state.disabled && (hover_ || dragging_ || state.focused);
    strip(mid - line, mid + 2 * line, length / 2 - grip, length / 2 + grip,
          highlighted ? c.accent : c.text);
    RestoreDC(dc, saved);
}

LRESULT CALLBACK Divider::procedure(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto* d = reinterpret_cast<Divider*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        d = static_cast<Divider*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        d->window_ = w;
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(d));
    }
    if (!d) return DefWindowProcW(w, msg, wp, lp);
    const bool across = d->axis_ == Axis::horizontal;
    switch (msg) {
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(nullptr, across ? IDC_SIZEWE : IDC_SIZENS));
        return TRUE;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        d->buffer_.present(w, dc, ps.rcPaint, [d](HDC target) { d->paint(target); });
        EndPaint(w, &ps);
        return 0;
    }
    case WM_PRINTCLIENT: d->paint(reinterpret_cast<HDC>(wp)); return 0;
    case WM_LBUTTONDOWN:
        SetFocus(w);
        SetCapture(w);
        d->dragging_ = GetCapture() == w;
        d->original_ = d->ratio_;
        d->grabOffset_ = d->pointer(lp) - d->range_.first(d->ratio_);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_MOUSEMOVE:
        if (!d->hover_) {
            TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, w, 0};
            d->hover_ = TrackMouseEvent(&t) != FALSE;
            InvalidateRect(w, nullptr, FALSE);
        }
        if (d->dragging_) d->move(d->pointer(lp) - d->grabOffset_);
        return 0;
    case WM_MOUSELEAVE:
        d->hover_ = false;
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_LBUTTONUP:
        if (d->dragging_) {
            d->move(d->pointer(lp) - d->grabOffset_);
            d->finish(false);
        }
        return 0;
    case WM_CAPTURECHANGED: case WM_CANCELMODE: case WM_KILLFOCUS:
        d->finish(true);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_GETDLGCODE: {
        auto* key = reinterpret_cast<MSG*>(lp);
        if (d->dragging_ && key && key->wParam == VK_ESCAPE) return DLGC_WANTMESSAGE;
        return DLGC_WANTARROWS;
    }
    case WM_KEYDOWN: {
        if (wp == VK_ESCAPE && d->dragging_) { d->finish(true); return 0; }
        const int position = d->range_.first(d->ratio_);
        const int step = std::max(1, d->range_.handle);
        if (wp == (across ? VK_LEFT : VK_UP)) d->move(position - step);
        else if (wp == (across ? VK_RIGHT : VK_DOWN)) d->move(position + step);
        else break;
        return 0;
    }
    case WM_ENABLE:
        if (!wp) d->finish(true);
        [[fallthrough]];
    case WM_SETFOCUS:
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_NCDESTROY:
        d->dragging_ = false;
        d->window_ = nullptr;
        SetWindowLongPtrW(w, GWLP_USERDATA, 0);
        break;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
} // namespace xn::ui::win32
