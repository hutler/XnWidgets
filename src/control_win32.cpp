#include "control_win32.hpp"
#include "icon_win32.hpp"
#include "skin_win32.hpp"
#include "actions_win32.hpp"
#include "number_step.hpp"

#include <commctrl.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>

namespace xn::ui::win32 {
namespace {
bool isButton(Type type) {
    return type == Type::button || type == Type::colorPicker || isCheckable(type);
}

std::wstring windowText(HWND window) {
    std::wstring result(GetWindowTextLengthW(window) + 1, L'\0');
    result.resize(GetWindowTextW(window, result.data(), static_cast<int>(result.size())));
    return result;
}

void box(HDC dc, RECT bounds, Color fill, Color border, int radius, bool circle = false) {
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCBrushColor(dc, native(fill));
    SetDCPenColor(dc, native(border));
    if (circle) Ellipse(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
    else if (radius) RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, radius * 2, radius * 2);
    else Rectangle(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
}

void drawCheck(HDC dc, const RECT& icon, int stroke, Color color) {
    const LONG size = icon.right - icon.left;
    HPEN pen = CreatePen(PS_SOLID, stroke, native(color));
    auto old = SelectObject(dc, pen);
    POINT tick[] = {{icon.left + size/5, icon.top + size/2}, {icon.left + size*2/5, icon.top + size*7/10},
                    {icon.left + size*4/5, icon.top + size*3/10}};
    Polyline(dc, tick, 3);
    SelectObject(dc, old);
    DeleteObject(pen);
}

}

const SkinAtlas* Control::artwork(Type type) const {
    if (appearance->highContrast || !theme->artwork) return nullptr;
    const auto& art=*theme->artwork;
    const SkinAtlas* atlas=nullptr;
    switch (type) {
    case Type::button: case Type::toggleButton: atlas=&art.buttons; break;
    case Type::textField: case Type::numberField: case Type::multiline: case Type::comboBox: atlas=&art.fields; break;
    case Type::tabs: atlas=&art.tabs; break;
    default: break;
    }
    return atlas && atlas->valid() ? atlas : nullptr;
}
int Control::artRow(bool field) const {
    if (!IsWindowEnabled(window)) return 3;
    if (field ? GetFocus()==window || choosing : (SendMessageW(window,BM_GETSTATE,0,0)&(BST_PUSHED|BST_CHECKED))!=0) return 2;
    return hover ? 1 : 0;
}
double Control::artScale() const { return GetDpiForWindow(window) * *scale / 9600.0; }

ControlPaint Control::colors() const {
    const auto type = widget->type;
    const LRESULT flags = isButton(type) ? SendMessageW(window, BM_GETSTATE, 0, 0) : 0;
    ControlState state;
    state.checked = (flags & BST_CHECKED) != 0;
    state.hover = hover;
    state.pressed = (flags & BST_PUSHED) != 0;
    state.focused = GetFocus() == window;
    state.disabled = !IsWindowEnabled(window);
    if (type == Type::comboBox) state.pressed = choosing;
    if (type == Type::slider) state.pressed = GetCapture() == window;
    auto paint=colors(state);
    if (const auto* art=artwork(type); art && type!=Type::tabs) {
        const int row=artRow(type!=Type::button && type!=Type::toggleButton);
        paint.background=art->center(row);
        paint.text=art->text[row];
    }
    return paint;
}

ControlPaint Control::colors(ControlState state) const {
    const auto type = widget->type;
    const auto rule = theme->controls.find(type);
    return controlPaint(appearance->colors, type, rule == theme->controls.end() ? nullptr : &rule->second,
                        style.get(), state);
}

void Control::refreshColorCaption() const {
    std::wstring caption = widget->text;
    if (!caption.empty()) caption += L"  ";
    caption += formatColor(widget->color) + L"…";
    SetWindowTextW(window, caption.c_str()); // Also exposes the value to native accessibility clients.
    InvalidateRect(window, nullptr, FALSE);
}

void Control::setSliderValue(int value) {
    sliderPosition = std::clamp(value, widget->sliderMin, widget->sliderMax);
    if (SendMessageW(window, TBM_GETPOS, 0, 0) == sliderPosition) return;
    SendMessageW(window, TBM_SETPOS, TRUE, sliderPosition);
    InvalidateRect(window, nullptr, FALSE);
}

void Control::setSelectedIndex(int index) {
    if (index < 0 || static_cast<size_t>(index) >= widget->options.size()) index = -1;
    committedIndex = static_cast<int>(SendMessageW(window, CB_SETCURSEL, index, 0));
    InvalidateRect(window, nullptr, FALSE);
}

bool Control::comboNotification(UINT code) {
    switch (code) {
    case CBN_DROPDOWN: choosing = true; break;
    case CBN_SELENDCANCEL:
        if (choosing) setSelectedIndex(committedIndex);
        break;
    case CBN_CLOSEUP: choosing = false; break;
    case CBN_SELCHANGE:
        if (choosing) break;
        [[fallthrough]];
    case CBN_SELENDOK: {
        int next = static_cast<int>(SendMessageW(window, CB_GETCURSEL, 0, 0));
        if (next == committedIndex) break;
        committedIndex = next;
        InvalidateRect(window, nullptr, FALSE);
        return true;
    }
    }
    InvalidateRect(window, nullptr, FALSE);
    return false;
}

void Control::drawComboItem(const DRAWITEMSTRUCT& item) const {
    const bool field = (item.itemState & ODS_COMBOBOXEDIT) != 0;
    ControlState state;
    state.checked = (item.itemState & ODS_SELECTED) != 0;
    state.disabled = (item.itemState & ODS_DISABLED) != 0 || !IsWindowEnabled(window);
    const auto paint = field ? colors() : colors(state);
    COLORREF background = native(paint.background), text = native(paint.text);
    if (appearance->highContrast) {
        background = GetSysColor(state.checked ? COLOR_HIGHLIGHT : COLOR_WINDOW);
        text = GetSysColor(state.disabled ? COLOR_GRAYTEXT : state.checked ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT);
    }
    HDC dc = item.hDC;
    const int saved = SaveDC(dc);
    SetDCBrushColor(dc, background);
    FillRect(dc, &item.rcItem, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    if (item.itemID < widget->options.size()) {
        RECT r = item.rcItem;
        const int pad = std::max(1L, std::lround(5 * GetDpiForWindow(window) * *scale / 9600.0));
        InflateRect(&r, -pad, 0);
        SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0)));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, text);
        DrawTextW(dc, widget->options[item.itemID].c_str(), -1, &r,
                  DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    if (appearance->highContrast && (item.itemState & ODS_FOCUS)) DrawFocusRect(dc, &item.rcItem);
    RestoreDC(dc, saved);
}

void Control::paintCombo(HDC dc) const {
    const int saved = SaveDC(dc);
    RECT r{};
    GetClientRect(window, &r);
    const auto c = colors();
    if (!drawAtlas(dc,r,artwork(Type::comboBox),artRow(true),artScale())) box(dc,r,c.background,c.border,0);
    COMBOBOXINFO info{sizeof(info)};
    if (GetComboBoxInfo(window, &info)) {
        DRAWITEMSTRUCT field{};
        field.hDC = dc;
        field.rcItem = info.rcItem;
        field.itemID = static_cast<UINT>(SendMessageW(window, CB_GETCURSEL, 0, 0));
        field.itemState = ODS_COMBOBOXEDIT;
        drawComboItem(field);
        const int x = (info.rcButton.left + info.rcButton.right) / 2;
        const int y = (r.bottom + r.top) / 2;
        const int half = std::max(2L, std::lround(4 * GetDpiForWindow(window) * *scale / 9600.0));
        POINT arrow[] = {{x - half, y - half / 2}, {x + half, y - half / 2}, {x, y + half / 2}};
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SelectObject(dc, GetStockObject(DC_PEN));
        SetDCBrushColor(dc, native(c.text));
        SetDCPenColor(dc, native(c.text));
        Polygon(dc, arrow, 3);
    }
    RestoreDC(dc, saved);
}

bool Control::attach() {
    return SetWindowSubclass(window, procedure, 1, reinterpret_cast<DWORD_PTR>(this)) != FALSE;
}

void Control::paintTabs(HDC dc) const {
    const int saved = SaveDC(dc);
    RECT client{};
    GetClientRect(window, &client);
    auto fill = [&](RECT r, Color color) {
        SetDCBrushColor(dc, native(color));
        FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    };
    const auto normal = colors(ControlState{});
    fill(client, normal.background);
    fill({0, client.bottom - 1, client.right, client.bottom}, normal.border);
    SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0)));
    SetBkMode(dc, TRANSPARENT);
    const int selected = TabCtrl_GetCurSel(window);
    const int underline = std::max(1L, std::lround(2 * GetDpiForWindow(window) * *scale / 9600.0));
    for (int i = 0; i < static_cast<int>(widget->options.size()); ++i) {
        RECT r{};
        if (!TabCtrl_GetItemRect(window, i, &r) || !RectVisible(dc, &r)) continue;
        ControlState state;
        state.checked = i == selected;
        state.hover = i == hotTab;
        state.focused = state.checked && GetFocus() == window;
        state.disabled = !IsWindowEnabled(window);
        const auto paint = colors(state);
        r.top = 0;
        r.bottom = client.bottom - 1;
        const int row=state.disabled ? 3 : state.checked ? 2 : state.hover ? 1 : 0;
        const auto* art=artwork(Type::tabs);
        const bool skinned=drawAtlas(dc,r,art,row,artScale());
        if (!skinned) fill(r,paint.background);
        SetTextColor(dc,native(skinned ? art->text[row] : paint.text));
        RECT caption=r;
        const int side=std::lround(16*artScale());
        if (size_t(i)<widget->tabIcons.size() && widget->tabIcons[i] && r.right-r.left>=2*side) {
            drawIcon(dc,*widget->tabIcons[i],r.left+side/2,(r.bottom-side)/2,side);
            caption.left+=side+side/2;
        }
        DrawTextW(dc, widget->options[i].c_str(), -1, &caption, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        if (!skinned && (state.checked || state.hover))
            fill({r.left, client.bottom - underline, r.right, client.bottom}, state.checked ? paint.accent : paint.border);
        if (state.focused && !(SendMessageW(window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) {
            InflateRect(&r, -underline, -underline);
            DrawFocusRect(dc, &r);
        }
    }
    RestoreDC(dc, saved);
}

void Control::paintSlider(HDC dc) const {
    const int saved = SaveDC(dc);
    RECT client{}, thumb{}, channel{};
    GetClientRect(window, &client);
    SendMessageW(window, TBM_GETTHUMBRECT, 0, reinterpret_cast<LPARAM>(&thumb));
    SendMessageW(window, TBM_GETCHANNELRECT, 0, reinterpret_cast<LPARAM>(&channel));
    const auto paint = colors();
    auto fill = [&](RECT r, Color color) {
        SetDCBrushColor(dc, native(color));
        FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    };
    fill(client, paint.background);
    const LONG x = (thumb.left + thumb.right) / 2, y = (thumb.top + thumb.bottom) / 2;
    const LONG halfTrack = std::max(1L, (thumb.bottom - thumb.top) / 10);
    fill({channel.left, y - halfTrack, channel.right, y + halfTrack}, colors(ControlState{}).border);
    fill({channel.left, y - halfTrack, x, y + halfTrack}, paint.accent);
    box(dc, thumb, paint.accent, paint.border, (thumb.right - thumb.left) / 2);
    if (GetFocus() == window && !(SendMessageW(window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS))
        DrawFocusRect(dc, &client);
    RestoreDC(dc, saved);
}

void Control::paintFace(HDC dc) const {
    if (widget->type == Type::toolbar) {
        RECT r{};
        GetClientRect(window, &r);
        auto old = SetDCBrushColor(dc, native(colors().background));
        FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SetDCBrushColor(dc, old);
    } else if (widget->type == Type::progress) {
        RECT r{};
        GetClientRect(window, &r);
        const auto paint = colors();
        const int saved = SaveDC(dc);
        box(dc, r, paint.background, paint.border, 0);
        InflateRect(&r, -1, -1);
        r.right = r.left + MulDiv(r.right - r.left, static_cast<int>(SendMessageW(window, PBM_GETPOS, 0, 0)), 100);
        SetDCBrushColor(dc, native(paint.accent));
        FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        RestoreDC(dc, saved);
    } else if (widget->type == Type::groupBox) paintGroup(dc);
    else if (widget->type == Type::tabs) paintTabs(dc);
    else if (widget->type == Type::comboBox) paintCombo(dc);
    else if (widget->type == Type::slider) paintSlider(dc);
    else paintButton(dc);
}

void Control::paintGroup(HDC dc) const {
    const int saved = SaveDC(dc);
    RECT frame{};
    GetClientRect(window, &frame);
    ControlState state;
    state.disabled = !IsWindowEnabled(window);
    const auto paint = colors(state);
    HBRUSH brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, native(paint.background));
    FillRect(dc, &frame, brush);
    SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0)));
    const auto title = windowText(window);
    const double factor = GetDpiForWindow(window) * *scale / 9600.0;
    const int pad = static_cast<int>(std::lround(groupPadding * factor));
    const int gap = std::max(1L, std::lround(4 * factor));
    RECT caption{};
    DrawTextW(dc, title.c_str(), static_cast<int>(title.size()), &caption, DT_CALCRECT | DT_SINGLELINE);
    OffsetRect(&caption, pad, 0);
    caption.right = std::min<LONG>(caption.right, std::max<LONG>(pad, frame.right - pad));
    frame.top = caption.bottom / 2;
    SetDCBrushColor(dc, native(paint.border));
    FrameRect(dc, &frame, brush);
    if (!title.empty()) {
        RECT cutout = caption;
        InflateRect(&cutout, gap, 0);
        SetDCBrushColor(dc, native(paint.background));
        FillRect(dc, &cutout, brush);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, native(paint.text));
        UINT format = DT_SINGLELINE | DT_END_ELLIPSIS;
        if (SendMessageW(window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL) format |= DT_HIDEPREFIX;
        DrawTextW(dc, title.c_str(), static_cast<int>(title.size()), &caption, format);
    }
    RestoreDC(dc, saved);
}

void Control::paintButton(HDC dc) const {
    const int saved = SaveDC(dc);
    RECT r{};
    GetClientRect(window, &r);
    const auto c = colors();
    const auto& p = appearance->colors;
    const auto px = [&](int v) { return static_cast<int>(std::lround(v * GetDpiForWindow(window) * *scale / 9600.0)); };
    const bool toggle = widget->type == Type::toggleButton;
    const bool picker = widget->type == Type::colorPicker;
    const bool section = widget->type == Type::section;
    const bool push = widget->type == Type::button || toggle || picker || section;
    const bool radio = widget->type == Type::radioButton;
    const auto state = isCheckable(widget->type) ? SendMessageW(window, BM_GETCHECK, 0, 0) : BST_UNCHECKED;
    const bool checked = state == BST_CHECKED;
    SetDCBrushColor(dc, native(push ? p.background : c.background));
    FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    if (push) {
        const auto buttonStyle = GetWindowLongPtrW(window, GWL_STYLE) & BS_TYPEMASK;
        const bool primary = buttonStyle == BS_DEFPUSHBUTTON && IsWindowEnabled(window);
        if (!drawAtlas(dc,r,artwork(widget->type),artRow(false),artScale()))
            box(dc, r, c.background, primary && GetFocus() != window ? c.accent : c.border,
                std::min<int>(px(c.cornerRadius), (r.bottom - r.top) / 2));
        if (toggle && checked) {
            const int size = std::min<int>(px(16), r.bottom);
            const int top = (r.bottom - size) / 2;
            drawCheck(dc, {px(7), top, px(7) + size, top + size}, std::max(1, px(2)), c.text);
        }
    } else {
        const int size = std::min<int>(px(16), r.bottom);
        RECT icon{1, (r.bottom - size) / 2, size + 1, (r.bottom + size) / 2};
        box(dc, icon, checked ? c.accent : c.background, checked ? c.accent : c.border, px(3), radio);
        if (state == BST_INDETERMINATE) {
            InflateRect(&icon,-size/4,-(size-px(2))/2);
            box(dc, icon, c.text, c.text, 0);
        } else if (checked && radio) {
            InflateRect(&icon, -size / 3, -size / 3);
            box(dc, icon, p.onAccent, p.onAccent, 0, true);
        } else if (checked) {
            drawCheck(dc, icon, std::max(1, px(2)), p.onAccent);
        }
        r.left += size + px(7);
    }
    SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0)));
    SetTextColor(dc, native(c.text));
    SetBkMode(dc, TRANSPARENT);
    const auto flags = SendMessageW(window, WM_QUERYUISTATE, 0, 0);
    UINT format = DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | (push ? DT_CENTER : DT_LEFT);
    if (flags & UISF_HIDEACCEL) format |= DT_HIDEPREFIX;
    const auto caption = windowText(window);
    RECT textBounds = r;
    if (picker) {
        const int size = std::min<int>(px(18), r.bottom);
        const int top = (r.bottom - size) / 2;
        box(dc, {px(9), top, px(9) + size, top + size}, widget->color, c.border, px(3));
    }
    if (section) {
        RECT arrow{px(8), 0, px(24), r.bottom};
        DrawTextW(dc, checked ? L"▾" : L"▸", 1, &arrow, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        format = (format & ~DT_CENTER) | DT_LEFT;
    }
    const bool iconOnly = widget->showsIconOnly();
    const bool hasIcon = widget->icon && widget->icon->rasterFor(1);
    if (hasIcon) {
        const int size = std::min<int>({r.right, r.bottom, px(18)}), top = (r.bottom - size) / 2;
        const int left = iconOnly ? (r.right - size) / 2 : px(8);
        drawIcon(dc, *widget->icon, left, top, size);
    }
    if (toggle || picker || section || hasIcon) {
        textBounds.left += px(picker || hasIcon ? 32 : 24);
        textBounds.right -= px(8);
    }
    if (!iconOnly) DrawTextW(dc, caption.c_str(), static_cast<int>(caption.size()), &textBounds, format);
    if (GetFocus() == window && !(flags & UISF_HIDEFOCUS)) {
        InflateRect(&r, push ? -px(4) : 0, -px(3));
        SetDCBrushColor(dc, native(toggle && checked ? c.text : c.accent));
        FrameRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    RestoreDC(dc, saved);
}

void Control::layoutStepButtons() const {
    RECT r{};
    GetClientRect(window, &r);
    const int gap = std::max(1L, r.bottom / 12);
    const int side = std::max(0L, std::min(r.bottom - 2 * gap, r.right / 3 - gap));
    const int margin = 2 * (side + gap) + gap;
    int x = r.right - margin + gap;
    for (auto* part : stepButtons) {
        SetWindowPos(part->window, nullptr, x, (r.bottom - side) / 2, side, side,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
        x += side + gap;
    }
    SendMessageW(window, EM_SETMARGINS, EC_RIGHTMARGIN, MAKELPARAM(0, margin));
}

void Control::updateStepButtons() const {
    const auto value = parseNumber(windowText(window));
    const bool enabled = IsWindowEnabled(window) && value.has_value();
    EnableWindow(stepButtons[0]->window, enabled && *value > widget->numberRange->minimum);
    EnableWindow(stepButtons[1]->window, enabled && *value < widget->numberRange->maximum);
}

void Control::stepNumber(bool increase) const {
    if (!IsWindowEnabled(window)) return;
    const auto text = steppedNumberText(windowText(window), *widget->numberRange, increase);
    if (text) {
        SetWindowTextW(window, text->c_str());
        const auto end = static_cast<int>(text->size());
        SendMessageW(window, EM_SETSEL, end, end);
    }
}

void Control::paintEditBorder(HDC dc) const {
    RECT r;
    GetWindowRect(window, &r);
    OffsetRect(&r, -r.left, -r.top);
    if (const auto* art=artwork(widget->type)) {
        // Only the nonclient frame belongs to the skin. EDIT owns text, selection, caret and IME.
        RECT client{};
        GetClientRect(window,&client);
        MapWindowPoints(window,nullptr,reinterpret_cast<POINT*>(&client),2);
        RECT outer{};
        GetWindowRect(window,&outer);
        OffsetRect(&client,-outer.left,-outer.top);
        const int saved=SaveDC(dc);
        ExcludeClipRect(dc,client.left,client.top,client.right,client.bottom);
        drawAtlas(dc,r,art,artRow(true),artScale());
        RestoreDC(dc,saved);
        return;
    }
    const auto previous = SetDCBrushColor(dc, native(colors().border));
    FrameRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetDCBrushColor(dc, previous);
}

LRESULT Control::drawTableHeader(const NMCUSTOMDRAW& draw) const {
    if (draw.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
    if (draw.dwDrawStage == CDDS_POSTPAINT) {
        // The native header paints the space beyond its last column in the system color.
        HWND header = draw.hdr.hwndFrom;
        RECT last{}, tail{};
        GetClientRect(header, &tail);
        if (Header_GetItemRect(header, Header_GetItemCount(header)-1, &last) && last.right < tail.right) {
            tail.left = last.right;
            auto old = SetDCBrushColor(draw.hdc, native(appearance->colors.raised));
            FillRect(draw.hdc, &tail, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            SetDCBrushColor(draw.hdc, old);
        }
        return CDRF_DODEFAULT;
    }
    if (draw.dwDrawStage != CDDS_ITEMPREPAINT || !widget->table ||
        draw.dwItemSpec >= widget->table->columns.size()) return CDRF_DODEFAULT;
    auto& palette = appearance->colors;
    auto dc = draw.hdc;
    int saved = SaveDC(dc);
    auto rect = draw.rc;
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, native(palette.raised));
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetDCBrushColor(dc, native(palette.border));
    RECT edge{rect.right - 1, rect.top, rect.right, rect.bottom};
    FillRect(dc, &edge, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetTextColor(dc, native(palette.text));
    SetBkMode(dc, TRANSPARENT);
    rect.left += std::max(1L, std::lround(6 * GetDpiForWindow(window) * *scale / 9600.0));
    rect.right -= 3;
    DrawTextW(dc, widget->table->columns[draw.dwItemSpec].title.c_str(), -1, &rect,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    RestoreDC(dc, saved);
    return CDRF_SKIPDEFAULT;
}

LRESULT CALLBACK Control::procedure(HWND w, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    auto& c = *reinterpret_cast<Control*>(data);
    if (msg == WM_NOTIFY && c.widget->type == Type::table && !c.appearance->highContrast) {
        auto* hdr = reinterpret_cast<NMHDR*>(lp);
        if (hdr && hdr->code == NM_CUSTOMDRAW && hdr->hwndFrom == ListView_GetHeader(w))
            return c.drawTableHeader(*reinterpret_cast<NMCUSTOMDRAW*>(lp));
    }
    if (msg == WM_CONTEXTMENU && c.widget->onContext) {
        MenuPoint point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        if (point.x==-1 && point.y==-1) {
            RECT rect{}; GetWindowRect(w,&rect); point={rect.left,rect.top};
        }
        auto notify=c.widget->onContext;
        notify(point);
        return 0;
    }
    if (msg == WM_CONTEXTMENU && !c.widget->contextMenu.empty())
        return SendMessageW(formWindow(w), msg, reinterpret_cast<WPARAM>(w), lp);
    if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(w, procedure, id);
        return DefSubclassProc(w, msg, wp, lp);
    }
    if (wp==VK_ESCAPE && (msg==WM_GETDLGCODE || msg==WM_KEYDOWN) &&
        c.widget->type==Type::textField && c.widget->clearOnEscape &&
        GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_SHIFT)>=0 && GetKeyState(VK_MENU)>=0 &&
        GetWindowTextLengthW(w)>0) {
        if (msg==WM_GETDLGCODE) return DefSubclassProc(w,msg,wp,lp) | DLGC_WANTMESSAGE;
        SetWindowTextW(w,L"");
        return 0;
    }
    if (c.stepButtons[1]) {
        if (msg == WM_SIZE || msg == WM_SETFONT || msg == WM_ENABLE) {
            const auto result = DefSubclassProc(w, msg, wp, lp);
            if (msg == WM_ENABLE) c.updateStepButtons();
            else c.layoutStepButtons();
            return result;
        }
        if ((wp == VK_UP || wp == VK_DOWN) && msg == WM_GETDLGCODE)
            return DefSubclassProc(w, msg, wp, lp) | DLGC_WANTARROWS;
        if ((wp == VK_UP || wp == VK_DOWN) && msg == WM_KEYDOWN) {
            c.stepNumber(wp == VK_UP);
            return 0;
        }
        if (msg == WM_COMMAND && HIWORD(wp) == BN_CLICKED) {
            HWND child = reinterpret_cast<HWND>(lp);
            if ((child == c.stepButtons[0]->window || child == c.stepButtons[1]->window) && IsWindowEnabled(child)) {
                SetFocus(w);
                c.stepNumber(child == c.stepButtons[1]->window);
                return 0;
            }
        }
    }
    const bool group = c.widget->type == Type::groupBox;
    const bool toolbar = c.widget->type == Type::toolbar;
    if (group || toolbar) {
        switch (msg) {
        case WM_HSCROLL: case WM_COMMAND: case WM_NOTIFY: case WM_DRAWITEM:
        case WM_CTLCOLORBTN: case WM_CTLCOLOREDIT: case WM_CTLCOLORSTATIC:
            return SendMessageW(formWindow(w), msg, wp, lp);
        // A group box hosting real children must participate in mouse hit testing.
        case WM_NCHITTEST: return HTCLIENT;
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_LBUTTONUP: return 0;
        case WM_PRINT: return DefWindowProcW(w, msg, wp, lp);
        }
    }
    if (c.appearance->highContrast) return DefSubclassProc(w, msg, wp, lp);
    const bool button = isButton(c.widget->type);
    const bool combo = c.widget->type == Type::comboBox;
    if (combo && msg == WM_CTLCOLORLISTBOX) {
        HDC dc = reinterpret_cast<HDC>(wp);
        const auto paint = c.colors(ControlState{});
        SetBkColor(dc, native(paint.background));
        SetTextColor(dc, native(paint.text));
        SetDCBrushColor(dc, native(paint.background));
        return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
    }
    const bool tabStrip = c.widget->type == Type::tabs;
    const bool painted = button || combo || tabStrip || group || toolbar || c.widget->type == Type::slider || c.widget->type == Type::progress;
    if (painted && msg == WM_ERASEBKGND) return 1;
    if (painted && msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        c.paintFace(dc);
        EndPaint(w, &ps);
        return 0;
    }
    if (painted && (msg == WM_PRINTCLIENT || (msg == WM_PRINT && (lp & PRF_CLIENT)))) {
        c.paintFace(reinterpret_cast<HDC>(wp));
        return 0;
    }
    bool repaint = false;
    switch (msg) {
    case WM_SETTEXT:
        repaint = group || c.widget->type == Type::toggleButton;
        break;
    case WM_CAPTURECHANGED: repaint = c.widget->type == Type::slider; break;
    case WM_MOUSEMOVE:
        if (tabStrip) {
            TCHITTESTINFO hit{{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}, 0};
            const int index = TabCtrl_HitTest(w, &hit);
            repaint = c.hotTab != index;
            c.hotTab = index;
        }
        if (!c.hover) {
            TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, w, 0};
            c.hover = TrackMouseEvent(&tracking) != FALSE;
            repaint = repaint || c.hover;
        }
        break;
    case WM_MOUSELEAVE:
        c.hover = false;
        c.hotTab = -1;
        repaint = true;
        break;
    case WM_SETFOCUS: case WM_KILLFOCUS: case WM_ENABLE: case WM_UPDATEUISTATE:
    case BM_SETCHECK: case BM_SETSTATE: case BM_SETSTYLE:
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_KEYUP: case WM_KEYDOWN:
        repaint = true;
        break;
    }
    const auto result = DefSubclassProc(w, msg, wp, lp);
    if (!IsWindow(w)) return result;
    if ((c.widget->type == Type::textField || c.widget->type == Type::numberField ||
         c.widget->type == Type::multiline) && msg == WM_NCPAINT) {
        if (HDC dc = GetWindowDC(w)) { c.paintEditBorder(dc); ReleaseDC(w, dc); }
    }
    if (repaint) RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME);
    return result;
}
} // namespace xn::ui::win32
