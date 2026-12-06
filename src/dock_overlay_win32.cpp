#include "dock_overlay_win32.hpp"

#include <algorithm>

namespace xn {
namespace {
constexpr const wchar_t* actions[]{L"Добавить во вкладки", L"Пристыковать слева", L"Пристыковать справа",
                                   L"Пристыковать сверху", L"Пристыковать снизу"};

HWND overlayChild(HWND parent, const wchar_t* name) {
    return CreateWindowExW(0, L"STATIC", name, WS_CHILD | WS_DISABLED | WS_CLIPSIBLINGS | SS_OWNERDRAW,
                           0, 0, 0, 0, parent, nullptr, GetModuleHandleW(nullptr), nullptr);
}

RECT pixels(Rect r, UINT dpi) {
    return {MulDiv(r.x, dpi, 96), MulDiv(r.y, dpi, 96),
            MulDiv(r.x + r.w, dpi, 96), MulDiv(r.y + r.h, dpi, 96)};
}

void place(HWND window, RECT r) {
    SetWindowPos(window, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top,
                 SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_SHOWWINDOW);
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
}

void fill(HDC dc, RECT r, ui::Color color) {
    SetDCBrushColor(dc, ui::win32::native(color));
    FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void drawTile(HDC dc, RECT r, Zone zone, const ui::Palette& colors, bool selected) {
    const LONG size = std::min(r.right - r.left, r.bottom - r.top);
    const LONG line = std::max(1L, size / 18);
    const auto face = selected ? colors.accent : colors.raised;
    const auto ink = selected ? colors.onAccent : colors.text;
    fill(dc, r, selected ? colors.onAccent : colors.border);
    InflateRect(&r, -line, -line);
    fill(dc, r, face);
    const LONG cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
    const LONG span = std::max(3L, size / 4);
    if (zone == Zone::tabs) {
        fill(dc, {cx - span, cy - span, cx + span, cy + span}, ink);
        fill(dc, {cx - span + line, cy - span + 3 * line, cx + span - line, cy + span - line}, face);
        return;
    }
    // Rotate one arrow and its docking edge so each direction has the same weight.
    auto rotate = [&](LONG x, LONG y) -> POINT {
        switch (zone) {
        case Zone::left:   return {cx - x, cy - y};
        case Zone::top:    return {cx + y, cy - x};
        case Zone::bottom: return {cx - y, cy + x};
        default:           return {cx + x, cy + y};
        }
    };
    POINT arrow[]{rotate(-span, -line), rotate(-line, -line), rotate(-line, -span + line),
                  rotate(span - 2 * line, 0), rotate(-line, span - line), rotate(-line, line), rotate(-span, line)};
    auto oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
    auto oldBrush = SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, ui::win32::native(ink));
    Polygon(dc, arrow, 7);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    const POINT a = rotate(span - line, -span), b = rotate(span + line, span);
    fill(dc, {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)}, ink);
}
} // namespace

const wchar_t* dockAction(Zone zone) { return actions[static_cast<size_t>(zone)]; }

void DockOverlay::show(HWND parent, UINT dpi, const DockGuides& guides, std::optional<Zone> selected, Rect preview) {
    selected_ = selected;
    if (preview.w > 0 && preview.h > 0) {
        if (!frame_) frame_ = overlayChild(parent, L"Предпросмотр стыковки");
        if (frame_) {
            const RECT r = pixels(preview, dpi);
            const int w = r.right - r.left, h = r.bottom - r.top, stroke = MulDiv(3, dpi, 96);
            HRGN border = CreateRectRgn(0, 0, w, h);
            HRGN inside = CreateRectRgn(stroke, stroke, std::max(stroke, w - stroke), std::max(stroke, h - stroke));
            if (inside) { CombineRgn(border, border, inside, RGN_DIFF); DeleteObject(inside); }
            if (!SetWindowRgn(frame_, border, TRUE)) DeleteObject(border);
            place(frame_, r);
        }
    } else if (frame_) ShowWindow(frame_, SW_HIDE);

    for (const DockGuide& guide : guides) {
        HWND& tile = tiles_[static_cast<size_t>(guide.zone)];
        if (guide.bounds.w > 0) {
            if (!tile) tile = overlayChild(parent, dockAction(guide.zone));
            if (tile) place(tile, pixels(guide.bounds, dpi));
        } else if (tile) ShowWindow(tile, SW_HIDE);
    }
}

void DockOverlay::hide() {
    if (frame_) ShowWindow(frame_, SW_HIDE);
    for (HWND tile : tiles_) if (tile) ShowWindow(tile, SW_HIDE);
}

bool DockOverlay::draw(const DRAWITEMSTRUCT& item, const ui::Palette& colors) const {
    if (item.CtlType != ODT_STATIC) return false;
    if (item.hwndItem == frame_) {
        fill(item.hDC, item.rcItem, colors.accent);
        return true;
    }
    for (size_t i = 0; i < tiles_.size(); ++i) {
        if (item.hwndItem == tiles_[i]) {
            const auto zone = static_cast<Zone>(i);
            drawTile(item.hDC, item.rcItem, zone, colors, selected_ == zone);
            return true;
        }
    }
    return false;
}

} // namespace xn
