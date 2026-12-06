#include "dock.hpp"
#include "dock_overlay_win32.hpp"
#include "divider_win32.hpp"
#include "embedded_win32.hpp"
#include "xn/dock.hpp"
#include "paint_buffer_win32.hpp"
#include "theme_win32.hpp"
#include "workspace_layout_win32.hpp"

#include <windows.h>
#include <windowsx.h>
#include <algorithm>
#include <map>
#include <set>
#include <cmath>
#include <cstdlib>
#include <list>
#include <string>

namespace xn::dock::detail {

constexpr wchar_t windowClass[] = L"XnWidgets.Workspace";
constexpr int tabHeight = 34, footerHeight = 26;
struct Session;

struct Host {
    Session* owner = nullptr;
    HWND hwnd = nullptr;
    UINT dpi = 96;
    bool keepWhenEmpty = false;
    bool startMaximized = false;
    DockOverlay overlay;
    std::optional<POINT> captionGrab;
    RECT moveStart{};
    ui::win32::Appearance appearance{};
    ui::Theme theme;
    Node root;
    struct Bar { std::unique_ptr<ui::win32::Divider> divider; Node* node = nullptr; };
    std::vector<Bar> bars;
    ui::win32::PaintBuffer buffer;
};

struct Drag {
    Host* from = nullptr;
    Node* source = nullptr;
    PanelId panel = 0;
    POINT start{};
    bool moving = false;
    Host* over = nullptr;
    Node* target = nullptr;
    Zone zone = Zone::tabs;
    bool canDetach = false;
    LONG_PTR dragStyles = 0;
    Rect guideBounds{};
    UINT guideDpi = 0;
    bool caption = false;
};

struct RegisteredPanel {
    Panel definition;
    std::unique_ptr<ui::win32::EmbeddedForm> view;
};

struct Session {
    std::wstring title;
    std::function<ui::Theme()> theme;
    std::map<PanelId, RegisteredPanel> panels;
    std::vector<PanelId> order;
    std::list<Host> hosts; // Window procedures and drag operations retain stable host addresses.
    Drag drag;
    bool running = false;
    bool failed = false;
    bool quitRequested = false;
    bool layoutReady = false;
    std::filesystem::path layoutFile;

    void paint(Host& h, HDC dc);
    void arrangePanels(Host& h);
    void updateTitle(Host& h);
    void cancelDrag();
    void trackDrag(POINT screen);
    void finishTransfer(Host& source, Host& destination);
    void finishDrag(POINT screen);
    bool detach(Host& h, Node& group, PanelId panel, POINT screen);
    struct Location { Host* host = nullptr; Node* group = nullptr; };
    Location locate(PanelId id);
    void fail() {
        failed = true;
        PostThreadMessageW(GetCurrentThreadId(), WM_NULL, 0, 0);
    }
    void press(Host& h, POINT screen, bool doubleClick);
    void closeHost(Host& closing);
    bool saveLayout() const;
    Host* createHost(RECT bounds);
    LRESULT message(Host* h, HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    int run(std::vector<std::vector<PanelId>> windows);
};

int logical(int pixels, UINT dpi) { return MulDiv(pixels, 96, dpi); }
int physical(int units, UINT dpi) { return MulDiv(units, dpi, 96); }

Rect client(const Host& h) {
    RECT r;
    GetClientRect(h.hwnd, &r);
    return {0, 0, logical(r.right, h.dpi), logical(r.bottom, h.dpi)};
}

Rect dockBounds(const Host& h) {
    Rect r = client(h);
    r.h = std::max(0, r.h - footerHeight);
    return r;
}

std::vector<Area> areas(Host& h, const Node* vacated = nullptr, std::vector<DockDivider>* dividers = nullptr) {
    return layout(h.root, dockBounds(h), vacated, dividers);
}

Point local(const Host& h, POINT screen) {
    ScreenToClient(h.hwnd, &screen);
    return {logical(screen.x, h.dpi), logical(screen.y, h.dpi)};
}

RECT native(Rect r) { return {r.x, r.y, r.x + r.w, r.y + r.h}; }

void fill(HDC dc, Rect r, ui::Color color) {
    if (r.w <= 0 || r.h <= 0) return;
    SetDCBrushColor(dc, ui::win32::native(color));
    RECT bounds = native(r);
    FillRect(dc, &bounds, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void label(HDC dc, Rect r, const wchar_t* value, ui::Color color, UINT align = DT_LEFT) {
    if (r.w <= 0 || r.h <= 0) return;
    SetTextColor(dc, ui::win32::native(color));
    RECT bounds = native(r);
    DrawTextW(dc, value, -1, &bounds, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX | align);
}

Rect tabRect(const Area& a, int index) {
    const int count = static_cast<int>(a.group->tabs.size());
    const int width = std::min(112, a.bounds.w / std::max(1, count));
    return {a.bounds.x + index * width, a.bounds.y, width, tabHeight};
}

class PanelCanvas final : public Canvas {
public:
    PanelCanvas(HDC dc, Rect body) : dc_(dc), body_(body) {}
    void fill(int x, int y, int w, int h, ui::Color color) override {
        detail::fill(dc_, {body_.x + x, body_.y + y, w, h}, color);
    }
    void text(int x, int y, int w, int h, std::wstring_view value, ui::Color color) override {
        if (value.empty() || w <= 0 || h <= 0) return;
        RECT r = native({body_.x + x, body_.y + y, w, h});
        SetTextColor(dc_, ui::win32::native(color));
        DrawTextW(dc_, value.data(), static_cast<int>(value.size()), &r,
                  DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
private:
    HDC dc_;
    Rect body_;
};

void Session::paint(Host& h, HDC dc) {
    const auto& palette = h.appearance.colors;
    // Input, hit tests and drawing share window-local logical units.
    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowExtEx(dc, 96, 96, nullptr);
    SetViewportExtEx(dc, h.dpi, h.dpi, nullptr);
    SetBkMode(dc, TRANSPARENT);
    HFONT font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    auto oldFont = SelectObject(dc, font);

    Rect window = client(h);
    fill(dc, {0, 0, window.w + 1, window.h + 1}, palette.background);
    for (const Area& a : areas(h)) {
        const Rect r = a.bounds;
        const int saved = SaveDC(dc);
        IntersectClipRect(dc, r.x, r.y, r.x + r.w, r.y + r.h);
        fill(dc, r, palette.surface);
        fill(dc, {r.x, r.y, r.w, tabHeight}, palette.raised);
        for (int i = 0; i < static_cast<int>(a.group->tabs.size()); ++i) {
            const auto panel = a.group->tabs[i];
            Rect tab = tabRect(a, i);
            if (panel == a.group->active) {
                fill(dc, tab, palette.selection);
                fill(dc, {tab.x, tab.y + tab.h - 2, tab.w, 2}, palette.accent);
            }
            label(dc, tab, panels.at(panel).definition.title.c_str(), panel == a.group->active ? palette.onSelection : palette.text, DT_CENTER);
        }
        Rect body{r.x, r.y + tabHeight, r.w, r.h - tabHeight};
        const int contentClip = SaveDC(dc);
        IntersectClipRect(dc, body.x, body.y, body.x + body.w, body.y + body.h);
        if (PanelId id = a.group->active) {
            if (auto* surface = std::get_if<Surface>(&panels.at(id).definition.content)) {
                PanelCanvas canvas(dc, body);
                if (body.w > 0 && body.h > 0) surface->paint(canvas, body.w, body.h, palette);
            }
        } else {
            label(dc, body, L"Перетащите вкладку сюда", palette.muted, DT_CENTER);
        }
        RestoreDC(dc, contentClip);
        RestoreDC(dc, saved);
    }
    Rect footer{0, window.h - footerHeight, window.w, footerHeight};
    fill(dc, footer, palette.raised);
    footer.x += 10;
    footer.w -= 20;
    const wchar_t* hint = L"Потяните вкладку к стрелке, чтобы пристыковать  ·  Esc — отмена";
    if (drag.over == &h && drag.target) hint = dockAction(drag.zone);
    else if (drag.from == &h && drag.canDetach) hint = L"Отпустите, чтобы открыть вкладку в отдельном окне";
    label(dc, footer, hint, palette.muted);
    SelectObject(dc, oldFont);
    DeleteObject(font);
}

void redraw(Host* h) {
    if (h && h->hwnd) InvalidateRect(h->hwnd, nullptr, FALSE);
}

void Session::arrangePanels(Host& h) {
    std::vector<DockDivider> positions;
    for (const Area& a : areas(h, nullptr, &positions)) {
        for (PanelId id : a.group->tabs) {
            auto& panel = panels.at(id);
            auto* form = std::get_if<ui::Form>(&panel.definition.content);
            if (!form) continue;
            if (!panel.view) {
                auto content = *form;
                if (content.title.empty()) content.title = panel.definition.title;
                if (theme) content.theme = h.theme;
                panel.view = ui::win32::embed(h.hwnd, std::move(content));
                if (!panel.view) { fail(); return; }
            }
            HWND child = panel.view->window();
            if (GetParent(child) != h.hwnd) {
                ShowWindow(child, SW_HIDE);
                if (!SetParent(child, h.hwnd)) { fail(); return; }
                if (theme) panel.view->setTheme(h.theme);
            }
            if (a.group->active != id) {
                ShowWindow(child, SW_HIDE);
                continue;
            }
            const Rect r = a.bounds;
            const int x = physical(r.x, h.dpi), y = physical(r.y + tabHeight, h.dpi);
            SetWindowPos(child, nullptr, x, y, physical(r.x + r.w, h.dpi) - x,
                         std::max(0, physical(r.y + r.h, h.dpi) - y),
                         SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_SHOWWINDOW);
        }
    }
    h.bars.resize(positions.size());
    for (size_t i = 0; i < positions.size(); ++i) {
        const auto& pos = positions[i];
        auto& bar = h.bars[i];
        bar.node = pos.branch;
        if (!bar.divider) {
            auto handle = std::make_unique<ui::win32::Divider>();
            if (!handle->create(h.hwnd, static_cast<int>(i + 1), L"Разделитель панелей", [this, &h, i](double value) {
                h.bars[i].node->ratio = value;
                arrangePanels(h);
            })) continue;
            handle->setAppearance(h.appearance, h.theme);
            bar.divider = std::move(handle);
        }
        const Rect r = pos.bounds;
        RECT bounds{physical(r.x, h.dpi), physical(r.y, h.dpi),
                    physical(r.x + r.w, h.dpi), physical(r.y + r.h, h.dpi)};
        bar.divider->arrange(bounds, pos.branch->axis, pos.range, pos.branch->ratio, h.dpi / 96.0);
    }
    // Present the workspace and its native children after all panes have moved.
    RedrawWindow(h.hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

void Session::updateTitle(Host& h) {
    std::wstring caption;
    for (const Area& a : areas(h)) {
        if (!a.group->active) continue;
        if (!caption.empty()) caption += L" + ";
        caption += panels.at(a.group->active).definition.title;
    }
    if (!caption.empty() && !title.empty()) caption += L" — ";
    caption += title;
    SetWindowTextW(h.hwnd, caption.c_str());
    arrangePanels(h);
}

void redrawFooter(Host& h) {
    RECT r{};
    GetClientRect(h.hwnd, &r);
    r.top = std::max(0L, r.bottom - physical(footerHeight + 1, h.dpi));
    InvalidateRect(h.hwnd, &r, FALSE);
}

void Session::cancelDrag() {
    if (!drag.from) return;
    auto hwnd = drag.from->hwnd;
    if (drag.over) {
        drag.over->overlay.hide();
        redrawFooter(*drag.over);
    }
    if (drag.canDetach) redrawFooter(*drag.from);
    const LONG_PTR dragStyles = drag.dragStyles;
    const bool capturedTab = !drag.caption;
    drag = {};
    if (capturedTab && GetCapture() == hwnd) ReleaseCapture();
    if (dragStyles) {
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & ~dragStyles);
        RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
    }
}

void Session::trackDrag(POINT screen) {
    if (!drag.from) return;
    if (!drag.moving) {
        UINT dpi = drag.from->dpi;
        if (std::abs(screen.x - drag.start.x) < GetSystemMetricsForDpi(SM_CXDRAG, dpi) &&
            std::abs(screen.y - drag.start.y) < GetSystemMetricsForDpi(SM_CYDRAG, dpi)) return;
        drag.moving = true;
        // A floating single-tab host is the item being dragged. Let native hit
        // testing see the window below it while the tab retains mouse capture.
        if (!drag.from->keepWhenEmpty && !drag.from->root.first && drag.source->tabs.size() == 1) {
            HWND hwnd = drag.from->hwnd;
            const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
            const LONG_PTR flags = WS_EX_LAYERED | WS_EX_TRANSPARENT;
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, style | flags);
            if (SetLayeredWindowAttributes(hwnd, 0, 144, LWA_ALPHA)) drag.dragStyles = flags & ~style;
            else SetWindowLongPtrW(hwnd, GWL_EXSTYLE, style);
        }
    }
    Host* over = nullptr;
    Node* target = nullptr;
    Zone zone = Zone::tabs;
    Rect targetBounds{};
    DockGuides guides{};
    HWND hit = WindowFromPoint(screen);
    HWND root = GetAncestor(hit, GA_ROOT);
    bool canDetach = MonitorFromPoint(screen, MONITOR_DEFAULTTONULL) != nullptr;
    for (Host& h : hosts) {
        if (!root || root != h.hwnd) continue;
        Point p = local(h, screen);
        // Include the host's side resize borders and the last physical pixel
        // when conversion at fractional DPI rounds up to the logical width.
        const int width = client(h).w;
        if (width <= 0) break;
        p.x = std::clamp(p.x, 0, width - 1);
        for (const Area& a : areas(h)) {
            if (!a.bounds.contains(p)) continue;
            const bool own = a.group == drag.source;
            const bool sides = !a.group->tabs.empty() && (!own || a.group->tabs.size() > 1);
            Rect body = a.bounds;
            body.y += tabHeight;
            body.h = std::max(0, body.h - tabHeight);
            guides = dockGuides(body, !own, sides);
            if (sides && body.contains(p)) zone = dropZone(body, p);
            bool onGuide = false;
            for (const DockGuide& guide : guides) {
                if (guide.bounds.contains(p)) { zone = guide.zone; onGuide = true; break; }
            }
            if (!own || sides) {
                over = &h;
                targetBounds = a.bounds;
            }
            if (own && (zone == Zone::tabs || !sides)) {
                canDetach = p.y >= a.bounds.y + tabHeight &&
                    (h.keepWhenEmpty || h.root.first || a.group->tabs.size() > 1);
                break;
            }
            // Moving by the title bar docks only on an explicit target. The
            // rest of the pane remains available for ordinary window placement.
            if (!drag.caption || onGuide) target = a.group;
            break;
        }
        break;
    }
    const Rect old = drag.guideBounds;
    if (over != drag.over || target != drag.target || zone != drag.zone || (over && over->dpi != drag.guideDpi) ||
        old.x != targetBounds.x || old.y != targetBounds.y || old.w != targetBounds.w || old.h != targetBounds.h) {
        if (drag.over && drag.over != over) {
            drag.over->overlay.hide();
            redrawFooter(*drag.over);
        }
        drag.over = over;
        drag.target = target;
        drag.zone = zone;
        drag.guideBounds = targetBounds;
        drag.guideDpi = over ? over->dpi : 0;
        if (over) {
            Rect outline{};
            if (target) outline = previewDrop(over->root, dockBounds(*over), *drag.source, drag.panel, *target, zone);
            over->overlay.show(over->hwnd, over->dpi, guides, target ? std::optional<Zone>{zone} : std::nullopt, outline);
            redrawFooter(*over);
        }
    }
    if (!over && drag.dragStyles) {
        RECT floating{};
        GetWindowRect(drag.from->hwnd, &floating);
        if (PtInRect(&floating, screen)) canDetach = false;
    }
    canDetach = !drag.caption && !target && canDetach;
    if (drag.canDetach != canDetach) {
        drag.canDetach = canDetach;
        redrawFooter(*drag.from);
    }
    if (!drag.caption) SetCursor(LoadCursorW(nullptr, target || drag.canDetach ? IDC_SIZEALL : IDC_NO));
}


void Session::finishTransfer(Host& source, Host& destination) {
    updateTitle(destination);
    if (failed || &source == &destination) return;
    if (!source.keepWhenEmpty && !source.root.first && source.root.tabs.empty()) {
        DestroyWindow(source.hwnd);
    } else {
        updateTitle(source);
    }
}

void Session::finishDrag(POINT screen) {
    if (!drag.from) return;
    if (!drag.caption) trackDrag(screen);
    const Drag done = drag;
    cancelDrag();
    if (done.target && movePanel(done.from->root, *done.source, done.panel, *done.target, done.zone)) {
        finishTransfer(*done.from, *done.over);
        SetForegroundWindow(done.over->hwnd);
        SetFocus(done.over->hwnd);
    } else if (done.moving && done.canDetach) {
        detach(*done.from, *done.source, done.panel, screen);
    }
}


RECT workArea(HMONITOR monitor) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(monitor, &info);
    return info.rcWork;
}

RECT detachedBounds(POINT screen, RECT work, UINT dpi) {
    const LONG w = std::min<LONG>(physical(480, dpi), work.right - work.left);
    const LONG height = std::min<LONG>(physical(360, dpi), work.bottom - work.top);
    const LONG x = std::clamp(screen.x - w / 3, work.left, work.right - w);
    const LONG y = std::clamp(screen.y, work.top, work.bottom - height);
    return {x, y, x + w, y + height};
}

bool Session::detach(Host& h, Node& group, PanelId panel, POINT screen) {
    const RECT work = workArea(MonitorFromPoint(screen, MONITOR_DEFAULTTONEAREST));
    if (Host* next = createHost(detachedBounds(screen, work, h.dpi))) {
        // A drop can create a window on a display with a different scale than the source.
        if (next->dpi != h.dpi) {
            const RECT r = detachedBounds(screen, work, next->dpi);
            SetWindowPos(next->hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        if (!movePanel(h.root, group, panel, next->root, Zone::tabs)) {
            DestroyWindow(next->hwnd);
            return false;
        }
        finishTransfer(h, *next);
        if (failed) return false;
        ShowWindow(next->hwnd, SW_SHOWNORMAL);
        return true;
    }
    return false;
}

Session::Location Session::locate(PanelId id) {
    if (running && !failed && panels.count(id)) {
        for (Host& h : hosts) {
            if (!h.hwnd) continue;
            for (const Area& a : areas(h)) {
                const auto& tabs = a.group->tabs;
                if (std::find(tabs.begin(), tabs.end(), id) != tabs.end()) return {&h, a.group};
            }
        }
    }
    return {};
}

void Session::press(Host& h, POINT screen, bool doubleClick) {
    const Point p = local(h, screen);
    for (const Area& a : areas(h)) {
        if (!a.bounds.contains(p)) continue;
        for (int i = 0; i < static_cast<int>(a.group->tabs.size()); ++i) {
            if (!tabRect(a, i).contains(p)) continue;
            const PanelId panel = a.group->tabs[i];
            a.group->active = panel;
            updateTitle(h);
            if (doubleClick) {
                detach(h, *a.group, panel, screen);
            } else {
                drag = {&h, a.group, panel, screen};
                SetCapture(h.hwnd);
            }
            return;
        }
        if (a.group->active && p.y >= a.bounds.y + tabHeight) {
            auto* surface = std::get_if<Surface>(&panels.at(a.group->active).definition.content);
            if (surface && surface->onPress) surface->onPress(p.x - a.bounds.x, p.y - a.bounds.y - tabHeight,
                                                              a.bounds.w, a.bounds.h - tabHeight);
        }
        return;
    }
}

POINT screenPoint(HWND hwnd, LPARAM packed) {
    POINT p{GET_X_LPARAM(packed), GET_Y_LPARAM(packed)};
    ClientToScreen(hwnd, &p);
    return p;
}

void Session::closeHost(Host& closing) {
    cancelDrag();
    if (closing.keepWhenEmpty && !layoutFile.empty()) {
        quitRequested = true;
        PostThreadMessageW(GetCurrentThreadId(), WM_NULL, 0, 0);
        return;
    }
    for (Host& other : hosts) {
        if (&other == &closing || !other.hwnd) continue;
        Node& target = *areas(other).front().group;
        // The entire closing tree is discarded together, so its nodes stay valid here.
        for (const Area& a : areas(closing)) {
            target.tabs.insert(target.tabs.end(), a.group->tabs.begin(), a.group->tabs.end());
        }
        if (!target.active && !target.tabs.empty()) target.active = target.tabs.front();
        updateTitle(other);
        break;
    }
    DestroyWindow(closing.hwnd);
}

bool Session::saveLayout() const {
    std::vector<WindowSnapshot> windows;
    for (const Host& h : hosts) if (h.hwnd) {
        auto frame = captureFrame(h.hwnd);
        if (!frame) return false;
        windows.push_back({std::move(*frame), h.root});
    }
    return replaceLayout(layoutFile, windows);
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* h = reinterpret_cast<Host*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        h = static_cast<Host*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        h->hwnd = hwnd;
        h->dpi = GetDpiForWindow(hwnd);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(h));
    }
    return h ? h->owner->message(h, hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT Session::message(Host* h, HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_CREATE || msg == WM_SETTINGCHANGE || msg == WM_SYSCOLORCHANGE ||
        msg == WM_THEMECHANGED) {
        h->theme = theme ? theme() : ui::Theme{};
        h->appearance = ui::win32::resolve(h->theme);
        for (auto& bar : h->bars) if (bar.divider) bar.divider->setAppearance(h->appearance, h->theme);
        if (theme) for (auto& entry : panels) {
            auto& view = entry.second.view;
            if (view && GetParent(view->window()) == hwnd) view->setTheme(h->theme);
        }
        ui::win32::applyCaption(hwnd, h->appearance);
        redraw(h);
    }
    switch (msg) {
    case WM_DRAWITEM: {
        const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (h->overlay.draw(item, h->appearance.colors)) return TRUE;
        break;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PRINTCLIENT: {
        HDC dc = reinterpret_cast<HDC>(wp);
        const int saved = SaveDC(dc);
        paint(*h, dc);
        RestoreDC(dc, saved);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC screen = BeginPaint(hwnd, &ps);
        h->buffer.present(hwnd, screen, ps.rcPaint, [this, h](HDC dc) { paint(*h, dc); });
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) arrangePanels(*h);
        return 0;
    case WM_DISPLAYCHANGE: {
        cancelDrag();
        if (IsIconic(hwnd) || MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL)) break;
        const RECT work = workArea(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST));
        RECT r;
        GetWindowRect(hwnd, &r);
        SetWindowPos(hwnd, nullptr, work.left, work.top,
                     std::min(work.right - work.left, r.right - r.left),
                     std::min(work.bottom - work.top, r.bottom - r.top), SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DPICHANGED: {
        h->dpi = HIWORD(wp);
        const auto& r = *reinterpret_cast<RECT*>(lp);
        SetWindowPos(hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        arrangePanels(*h);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto* info = reinterpret_cast<MINMAXINFO*>(lp);
        info->ptMinTrackSize = {physical(240, h->dpi), physical(160, h->dpi)};
        return 0;
    }
    case WM_NCLBUTTONDOWN:
        h->captionGrab.reset();
        if (wp == HTCAPTION && !h->keepWhenEmpty && !h->root.first && h->root.tabs.size() == 1)
            h->captionGrab = POINT{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        break;
    case WM_SYSCOMMAND:
        if ((wp & 0xfff0) == SC_MOVE && (wp & 0xf) != HTCAPTION) h->captionGrab.reset();
        break;
    case WM_ENTERSIZEMOVE:
        GetWindowRect(hwnd, &h->moveStart);
        break;
    case WM_MOVING:
        if (h->captionGrab) {
            if (!drag.from) {
                drag = {h, &h->root, h->root.active, *h->captionGrab};
                drag.caption = true;
            }
            if (drag.from != h || !drag.caption) break;
            const RECT& proposed = *reinterpret_cast<RECT*>(lp);
            POINT cursor{proposed.left + h->captionGrab->x - h->moveStart.left,
                         proposed.top + h->captionGrab->y - h->moveStart.top};
            POINT actual{};
            if (GetCursorPos(&actual) && PtInRect(&proposed, actual)) cursor = actual;
            trackDrag(cursor);
        }
        break;
    case WM_EXITSIZEMOVE: {
        h->captionGrab.reset();
        if (drag.from != h || !drag.caption) break;
        RECT placed{};
        GetWindowRect(hwnd, &placed);
        // A cancelled native move restores its starting placement. Windows owns
        // the capture and continues to handle snap, resizing and keyboard moves.
        if (drag.target && !EqualRect(&h->moveStart, &placed) && !(GetAsyncKeyState(VK_ESCAPE) & 0x8000) &&
            !(GetAsyncKeyState(VK_LBUTTON) & 0x8000))
            finishDrag({});
        else cancelDrag();
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        cancelDrag();
        SetFocus(hwnd);
        press(*h, screenPoint(hwnd, lp), msg == WM_LBUTTONDBLCLK);
        return 0;
    case WM_MOUSEMOVE:
        if (drag.from == h && !drag.caption) trackDrag(screenPoint(hwnd, lp));
        return 0;
    case WM_LBUTTONUP:
        if (drag.from == h && !drag.caption) finishDrag(screenPoint(hwnd, lp));
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) cancelDrag();
        break;
    case WM_ACTIVATEAPP:
        if (!wp) {
            h->captionGrab.reset();
            cancelDrag();
        }
        break;
    case WM_CANCELMODE:
        if (drag.from == h && drag.caption) h->captionGrab.reset();
        cancelDrag();
        break;
    case WM_CAPTURECHANGED:
        if (drag.from == h && !drag.caption) cancelDrag();
        break;
    case WM_CLOSE:
        closeHost(*h);
        return 0;
    case WM_ENDSESSION:
        if (wp && layoutReady && h->keepWhenEmpty && !failed && !layoutFile.empty()) saveLayout();
        return 0;
    case WM_NCDESTROY:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        h->hwnd = nullptr;
        if (std::none_of(hosts.begin(), hosts.end(), [](const Host& w) { return w.hwnd; }))
            PostThreadMessageW(GetCurrentThreadId(), WM_NULL, 0, 0);
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

Host* Session::createHost(RECT bounds) {
    Host& h = hosts.emplace_back();
    h.owner = this;
    HWND hwnd = CreateWindowExW(0, windowClass, title.c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
        nullptr, nullptr, GetModuleHandleW(nullptr), &h);
    if (!hwnd) {
        hosts.pop_back();
        return nullptr;
    }
    return &h;
}

BOOL CALLBACK collectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM data) {
    auto& monitors = *reinterpret_cast<std::vector<HMONITOR>*>(data);
    monitors.push_back(monitor);
    return TRUE;
}

RECT inset(RECT r) {
    InflateRect(&r, -(r.right - r.left) / 12, -(r.bottom - r.top) / 10);
    return r;
}

void showHost(const Host& h, int command) {
    const bool maximize = h.startMaximized && (command == SW_SHOWNORMAL || command == SW_SHOWNOACTIVATE ||
                                               command == SW_SHOWDEFAULT || command == SW_SHOW);
    ShowWindow(h.hwnd, maximize ? SW_SHOWMAXIMIZED : command);
    // On the first ShowWindow the shell can substitute its own normal show command.
    if (maximize && IsWindowVisible(h.hwnd) && !IsIconic(h.hwnd) && !IsZoomed(h.hwnd)) ShowWindow(h.hwnd, SW_MAXIMIZE);
}

int Session::run(std::vector<std::vector<PanelId>> windows) {
    if (running || order.empty()) return 1;
    if (windows.empty()) windows.push_back(order);
    std::set<PanelId> seen;
    for (const auto& tabs : windows) {
        if (tabs.empty()) return 1;
        for (PanelId id : tabs)
            if (!panels.count(id) || !seen.insert(id).second) return 1;
    }
    if (seen.size() != panels.size()) return 1;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    static const ATOM atom = [] {
        WNDCLASSW cls{};
        cls.style = CS_DBLCLKS;
        cls.hInstance = GetModuleHandleW(nullptr);
        cls.lpfnWndProc = windowProc;
        cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        cls.lpszClassName = windowClass;
        return RegisterClassW(&cls);
    }();
    if (!atom) return 1;

    std::vector<HMONITOR> monitors;
    EnumDisplayMonitors(nullptr, nullptr, collectMonitor, reinterpret_cast<LPARAM>(&monitors));
    if (monitors.empty()) return 1;
    const auto primary = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    const auto first = std::find(monitors.begin(), monitors.end(), primary);
    if (first != monitors.end()) std::iter_swap(monitors.begin(), first);

    running = true;
    failed = false;
    quitRequested = false;
    auto saved = layoutFile.empty() ? std::vector<WindowLayout>{} : loadLayout(layoutFile, order);
    const size_t count = saved.empty() ? windows.size() : saved.size();
    for (size_t i = 0; i < count; ++i) {
        auto monitor = saved.empty() ? monitors[i % monitors.size()] : savedMonitor(saved[i].frame, monitors);
        RECT work = workArea(monitor);
        if (saved.empty() && count == 2 && monitors.size() == 1) {
            const LONG mid = work.left + (work.right - work.left) / 2;
            if (i == 0) work.right = mid;
            else work.left = mid;
        }
        RECT r = inset(work);
        const int offset = static_cast<int>((i / monitors.size()) % 8) * 20;
        if (saved.empty() && count > 2) OffsetRect(&r, std::min<LONG>(offset, work.right - r.right),
                                          std::min<LONG>(offset, work.bottom - r.bottom));
        Host* h = createHost(r);
        if (!h) { failed = true; break; }
        h->keepWhenEmpty = i == 0;
        if (saved.empty()) {
            h->root.tabs = std::move(windows[i]);
            h->root.active = h->root.tabs.front();
        } else {
            if (!positionWindow(h->hwnd, monitor, saved[i].frame)) { failed = true; break; }
            h->startMaximized = saved[i].frame.maximized;
            h->root = std::move(saved[i].root);
        }
        updateTitle(*h);
        if (failed) break;
    }
    if (!failed) {
        layoutReady = true;
        for (Host& h : hosts) if (!h.keepWhenEmpty) showHost(h, SW_SHOWNOACTIVATE);
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        GetStartupInfoW(&startup);
        showHost(hosts.front(), startup.dwFlags & STARTF_USESHOWWINDOW ? startup.wShowWindow : SW_SHOWNORMAL);
    }

    MSG msg{};
    int result = 0;
    while (!failed && !quitRequested) {
        hosts.remove_if([](const Host& h) { return !h.hwnd; });
        if (hosts.empty()) break;
        const BOOL received = GetMessageW(&msg, nullptr, 0, 0);
        if (received <= 0) { result = received < 0 ? 1 : static_cast<int>(msg.wParam); break; }
        bool handled = false;
        for (const auto& entry : panels) {
            const auto& view = entry.second.view;
            if (!view) continue;
            const HWND child = view->window();
            if ((msg.hwnd == child || IsChild(child, msg.hwnd)) && IsDialogMessageW(child, &msg)) {
                handled = true;
                break;
            }
        }
        if (!handled) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    cancelDrag();
    if (!failed && !result && !layoutFile.empty() && !saveLayout()) failed = true;
    layoutReady = false;
    for (Host& h : hosts) if (h.hwnd) DestroyWindow(h.hwnd);
    for (auto& entry : panels) entry.second.view.reset();
    hosts.clear();
    running = false;
    return failed ? 1 : result;
}

} // namespace xn::dock::detail

namespace xn::dock {

Workspace::Workspace(std::wstring title, std::function<ui::Theme()> theme)
    : session_(std::make_unique<detail::Session>()) {
    session_->title = std::move(title);
    session_->theme = std::move(theme);
}
Workspace::~Workspace() = default;

bool Workspace::setLayoutFile(std::filesystem::path path) {
    if (session_->running) return false;
    if (!path.empty()) {
        std::error_code error;
        path = std::filesystem::absolute(path, error);
        if (error || !path.has_filename()) return false;
    }
    session_->layoutFile = std::move(path);
    return true;
}

bool Workspace::addPanel(Panel panel) {
    if (session_->running || panel.id <= 0 || panel.title.empty() || session_->panels.count(panel.id)) return false;
    if (auto* form = std::get_if<ui::Form>(&panel.content)) {
        if (!form->menus.empty() || !std::isfinite(form->scale) || form->scale <= 0) return false;
    } else if (!std::get<Surface>(panel.content).paint) return false;
    const auto id = panel.id;
    session_->panels.emplace(id, detail::RegisteredPanel{std::move(panel), {}});
    session_->order.push_back(id);
    return true;
}

int Workspace::run(std::vector<std::vector<PanelId>> windows) { return session_->run(std::move(windows)); }

bool Workspace::dockPanel(PanelId panel, PanelId target, Placement placement) {
    const auto from = session_->locate(panel), to = session_->locate(target);
    if (!from.host || !to.host || panel == target) return false;
    session_->cancelDrag();
    if (!movePanel(from.host->root, *from.group, panel, *to.group, placement)) return false;
    session_->finishTransfer(*from.host, *to.host);
    return !session_->failed;
}

bool Workspace::floatPanel(PanelId panel) {
    const auto from = session_->locate(panel);
    if (!from.host || (!from.host->keepWhenEmpty && !from.host->root.first && from.group->tabs.size() == 1)) return false;
    session_->cancelDrag();
    RECT r{};
    GetWindowRect(from.host->hwnd, &r);
    return session_->detach(*from.host, *from.group, panel, {(r.left + r.right) / 2, (r.top + r.bottom) / 2});
}

ui::FormView* Workspace::form(PanelId id) const {
    const auto it = session_->panels.find(id);
    if (it == session_->panels.end() || !it->second.view || !it->second.view->window()) return nullptr;
    return it->second.view.get();
}

void Workspace::repaint() {
    for (auto& h : session_->hosts) detail::redraw(&h);
}

} // namespace xn::dock
