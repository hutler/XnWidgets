#include "dock.hpp"
#include "surface_keys.hpp"
#include "surface_damage.hpp"
#include "files_win32.hpp"
#include "icon_win32.hpp"
#include "dock_tab.hpp"
#include "dock_overlay_win32.hpp"
#include "divider_win32.hpp"
#include "embedded_win32.hpp"
#include "xn/dock.hpp"
#include "command_menu_win32.hpp"
#include "paint_buffer_win32.hpp"
#include "skin_win32.hpp"
#include "native_runtime.hpp"
#include "workspace_commands.hpp"
#include "theme_win32.hpp"
#include "workspace_layout_win32.hpp"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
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
constexpr UINT workspaceCommandMessage = WM_APP+184;
struct Session;

struct Host {
    Session* owner = nullptr;
    HWND hwnd = nullptr;
    xn::detail::DropRegistration files;
    UINT dpi = 96;
    bool keepWhenEmpty = false;
    bool startMaximized = false;
    std::optional<WindowFrame> hiddenFrame;
    WinCommandMenu appBar;
    ui::MenuItems viewLabels; // Owner-drawn captions keep View's original native command IDs.
    WinCommandMenu* trackingMenu=nullptr;
    DockOverlay overlay;
    std::optional<POINT> captionGrab;
    RECT moveStart{};
    ui::win32::Appearance appearance{};
    ui::Theme theme;
    Node root;
    SurfaceKeys keyboard;
    wchar_t lead=0;
    PanelId focusPanel = 0, capturedPanel = 0;
    MouseButton capturedButton = MouseButton::none;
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
    bool closing = false, closeInside = false;
    PanelId reorder = 0;
};

struct RegisteredPanel {
    Panel definition;
    HWND lastFocus=nullptr;
    std::unique_ptr<ui::win32::EmbeddedForm> view;
    NativeRuntime native;
    size_t repaintSerial=0;
    HWND child() const {
        return view ? view->window() : static_cast<HWND>(native.state.handle.view);
    }
};

struct Session {
    std::wstring title;
    WorkspaceCaptions::DockHint dockHint{L"Потяните вкладку к стрелке, чтобы пристыковать  ·  Esc — отмена",L"Esc — отмена"};
    std::function<ui::Theme()> theme;
    std::map<PanelId, RegisteredPanel> panels;
    std::vector<PanelId> order;
    std::list<Host> hosts; // Window procedures and drag operations retain stable host addresses.
    Drag drag;
    bool running = false;
    bool failed = false;
    bool quitRequested = false;
    bool layoutReady = false;
    bool inFrame = false;
    WorkspaceCommands commands;
    WorkspaceCallbacks callbacks;
    std::optional<bool> systemClose;
    bool exit(CloseSource source) {
        if (!layoutReady || quitRequested || callbacks.decide({source,true})==CloseDecision::cancel) return false;
        quitRequested=true; PostThreadMessageW(GetCurrentThreadId(),WM_NULL,0,0); return true;
    }
    void frame();
    std::filesystem::path layoutFile;
    std::vector<std::vector<PanelId>> initialWindows;
    std::wstring menuTitle, resetCaption;
    ui::MenuItems appMenus;
    ui::MenuActions menuActions;
    std::vector<PanelId> menuPanels;
    TabPolicy tabPolicy;

    void paint(Host& h, HDC dc);
    bool redrawSurface(PanelId id,std::optional<SurfaceRect> region={});
    template<class Handler> bool dispatchSurface(PanelId id,Handler&& handler) {
        if (!id) return false;
        auto& panel=panels.at(id);
        const auto before=panel.repaintSerial;
        if (!handler()) return false;
        if (before==panel.repaintSerial) redrawSurface(id);
        return true;
    }
    void mountPanels(Host& h, Node& node);
    void arrangePanels(Host& h);
    void updateTitle(Host& h);
    void updateCaption(Host& h);
    void cancelDrag();
    void trackDrag(POINT screen);
    void finishTransfer(Host& source, Host& destination);
    void finishDrag(POINT screen);
    bool detach(Host& h, Node& group, PanelId panel, POINT screen);
    struct Location { Host* host = nullptr; Node* group = nullptr; };
    Location locate(PanelId id);
    bool popup(Host& target,ui::MenuPoint screen,const ui::MenuItems& items,const ui::MenuActions& actions);
    bool isVisible(PanelId id);
    bool setVisible(PanelId id, bool visible);
    bool resetLayout();
    bool attachMenu(HWND window);
    void refreshMenus();
    void fail() {
        failed = true;
        PostThreadMessageW(GetCurrentThreadId(), WM_NULL, 0, 0);
    }
    void press(Host& h, POINT screen, bool doubleClick);
    bool surfaceInput(Host& h, SurfaceInput event, POINT screen);
    void cancelInput(Host& h);
    void closeHost(Host& closing);
    bool saveLayout() const;
    Host* createHost(RECT bounds);
    LRESULT message(Host* h, HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    int run(std::vector<std::vector<PanelId>> windows, const WorkspaceEvents& events);
};

LRESULT CALLBACK workspaceKeys(int code,WPARAM remove,LPARAM data) {
    if (code==HC_ACTION && remove==PM_REMOVE) {
        auto& m=*reinterpret_cast<MSG*>(data);
        if ((m.message==WM_KEYDOWN || m.message==WM_SYSKEYDOWN) && m.hwnd) {
            HWND root=GetAncestor(m.hwnd,GA_ROOT);
            auto* host=reinterpret_cast<Host*>(GetPropW(root,L"XnWidgets.WorkspaceHost"));
            if (host && IsWindowEnabled(root)) {
                ui::Shortcut key{static_cast<wchar_t>(m.wParam),GetKeyState(VK_CONTROL)<0,
                                 GetKeyState(VK_MENU)<0,GetKeyState(VK_SHIFT)<0};
                const auto* events=host->owner->callbacks.events;
                const int index=host->owner->commands.find(key);
                if (events && routeShortcut(*events,key)) {
                    m.message=WM_NULL; m.wParam=0; m.lParam=0;
                } else if (index>=0) {
                    m.hwnd=root; m.message=workspaceCommandMessage; m.wParam=index; m.lParam=0;
                }
            }
        }
    }
    return CallNextHookEx(nullptr,code,remove,data);
}

NativeViewport viewport(HWND child) {
    RECT r{};
    GetClientRect(child,&r);
    return {{NativeBackend::win32,child},r.right,r.bottom,GetDpiForWindow(child)/96.0,
            r.right > 0 && r.bottom > 0 && IsWindowVisible(child) && !IsIconic(GetAncestor(child,GA_ROOT))};
}

LRESULT CALLBACK nativeProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* runtime = reinterpret_cast<NativeRuntime*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        runtime = static_cast<NativeRuntime*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(runtime));
    }
    if (msg == WM_DESTROY && runtime) runtime->destroy();
    if (msg == WM_LBUTTONDOWN) SetFocus(hwnd);
    const auto result = DefWindowProcW(hwnd,msg,wp,lp);
    if (runtime && (msg == WM_WINDOWPOSCHANGED || msg == WM_DPICHANGED_AFTERPARENT || msg == WM_SHOWWINDOW))
        runtime->update(viewport(hwnd));
    return result;
}

HWND createNative(HWND parent, RegisteredPanel& panel) {
    static const ATOM atom = [] {
        WNDCLASSW cls{};
        cls.lpfnWndProc = nativeProc;
        cls.hCursor = LoadCursorW(nullptr,IDC_ARROW);
        cls.hInstance = GetModuleHandleW(nullptr);
        cls.lpszClassName = L"XnWidgets.NativeViewport";
        return RegisterClassW(&cls);
    }();
    if (!atom) return nullptr;
    HWND child = CreateWindowExW(0,MAKEINTATOM(atom),panel.definition.title.c_str(),
        WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,0,0,0,0,parent,nullptr,GetModuleHandleW(nullptr),&panel.native);
    if (child) panel.native.create(std::get<NativePanel>(panel.definition.content),viewport(child));
    return child;
}

void Session::frame() {
    if (!layoutReady || quitRequested || failed || inFrame) return;
    inFrame = true;
    if (callbacks.events->onTick) callbacks.events->onTick();
    for (auto& entry : panels) {
        auto& native = entry.second.native;
        if (quitRequested || failed) break;
        if (native.callbacks) {
            native.update(viewport(static_cast<HWND>(native.state.handle.view)));
            native.frame();
        }
    }
    inFrame = false;
}

LRESULT CALLBACK clockProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data) {
    if (msg == WM_TIMER) { reinterpret_cast<Session*>(data)->frame(); return 0; }
    return DefSubclassProc(hwnd,msg,wp,lp);
}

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

Node* singleFloatingGroup(Host& h) {
    if (h.keepWhenEmpty) return nullptr;
    const auto visible = areas(h);
    if (visible.size() != 1 || visible.front().group->visibleTabs() != 1) return nullptr;
    return visible.front().group;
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

class PanelCanvas final : public Canvas {
public:
    using Canvas::overlay;
    PanelCanvas(HDC dc, Rect body) : dc_(dc), body_(body) {}
    std::optional<SurfaceRect> dirtyRect() const override {
        if (!body_.w) return {};
        const auto scale=pixelScale();
        const int saved=SaveDC(dc_);
        if (!saved) return {};
        SetMapMode(dc_,MM_TEXT);
        RECT pixels{};
        const int kind=GetClipBox(dc_,&pixels);
        RestoreDC(dc_,saved);
        if (kind==ERROR) return {};
        return paintBounds({pixels.left,pixels.top,pixels.right-pixels.left,pixels.bottom-pixels.top},body_,scale);
    }
    double pixelScale() const override {
        SIZE size{};
        return GetViewportExtEx(dc_,&size) ? size.cx/96. : 1.;
    }
    bool overlay(int x,int y,int w,int h,const ui::IconRaster& raster) override {
        if (!raster.valid() || w<=0 || h<=0) return false;
        auto bitmap=ui::win32::alphaBitmap(raster,raster.width,raster.height,raster.width,raster.height);
        if (!bitmap) return false;
        auto src=CreateCompatibleDC(dc_);
        bool ok=false;
        if (src) {
            auto old=SelectObject(src,bitmap);
            ok=GdiAlphaBlend(dc_,body_.x+x,body_.y+y,w,h,src,0,0,raster.width,raster.height,
                {AC_SRC_OVER,0,255,AC_SRC_ALPHA})!=FALSE;
            SelectObject(src,old);DeleteDC(src);
        }
        DeleteObject(bitmap);
        return ok;
    }
    bool blit(int x,int y,int w,int h,const ui::IconRaster& raster) override {
        if (!raster.valid() || w<=0 || h<=0) return false;
        BITMAPINFO info{};
        auto& b=info.bmiHeader;
        b.biSize=sizeof(b); b.biWidth=raster.width; b.biHeight=-raster.height; b.biPlanes=1; b.biBitCount=32;
        return StretchDIBits(dc_,body_.x+x,body_.y+y,w,h,0,0,raster.width,raster.height,
            raster.pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY)>0;
    }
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
    void line(int x, int y, int endX, int endY, ui::Color color) override {
        auto previous = SelectObject(dc_, GetStockObject(DC_PEN));
        SetDCPenColor(dc_, ui::win32::native(color));
        MoveToEx(dc_, body_.x + x, body_.y + y, nullptr);
        LineTo(dc_, body_.x + endX, body_.y + endY);
        SelectObject(dc_, previous);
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
        const RECT clip=native(r);
        if (!RectVisible(dc,&clip)) continue;
        const int saved = SaveDC(dc);
        IntersectClipRect(dc, r.x, r.y, r.x + r.w, r.y + r.h);
        fill(dc, r, palette.surface);
        RECT strip{r.x,r.y,r.x+r.w,r.y+tabHeight};
        if (RectVisible(dc,&strip)) {
            const auto* art=h.appearance.highContrast ? nullptr : h.theme.artwork.get();
            if (!ui::win32::drawAtlas(dc,strip,art ? &art->headers : nullptr,0,1.0))
                fill(dc,{r.x,r.y,r.w,tabHeight},palette.raised);
            int index = 0;
            const auto previewTabs=drag.reorder && a.group==drag.source
                ? tabPolicy.reordered(*a.group,drag.panel,drag.reorder) : std::vector<PanelId>{};
            for (auto panel : previewTabs.empty() ? a.group->tabs : previewTabs) {
                if (a.group->hidden.count(panel)) continue;
                Rect tab = tabBounds(a,index++,112,tabHeight);
                const bool active=panel==a.group->active;
                RECT bounds{tab.x,tab.y,tab.x+tab.w,tab.y+tab.h};
                const int row=active ? 2 : 0;
                const bool painted=ui::win32::drawAtlas(dc,bounds,art ? &art->tabs : nullptr,row,1.0);
                if (!painted && active) {
                    fill(dc, tab, palette.selection);
                    fill(dc, {tab.x, tab.y + tab.h - 2, tab.w, 2}, palette.accent);
                }
                const auto& definition=panels.at(panel).definition;
                const auto ink=painted ? art->tabs.text[row] : active ? palette.onSelection : palette.text;
                const auto close=tabCloseBounds(tab,tabPolicy.enabled(panel,menuPanels));
                if (close.w) tab.w=close.x-tab.x;
                PanelCanvas canvas(dc,{});
                if (definition.icon && tab.w>=32 && canvas.overlay(tab.x+5,tab.y+(tab.h-16)/2,16,16,*definition.icon)) {
                    tab.x+=24;tab.w-=26;
                }
                label(dc,tab,definition.title.c_str(),ink,DT_CENTER);
                drawCloseMark(close,drag.closing && drag.panel==panel && drag.closeInside,
                    [&](int x,int y,int xx,int yy){ canvas.line(x,y,xx,yy,ink); });
            }
        }
        Rect body{r.x, r.y + tabHeight, r.w, r.h - tabHeight};
        const int visible=IntersectClipRect(dc,body.x,body.y,body.x+body.w,body.y+body.h);
        if (visible==NULLREGION || body.w<=0 || body.h<=0) {
            RestoreDC(dc,saved);
            continue;
        }
        if (PanelId id = a.group->active) {
            if (auto* surface = std::get_if<Surface>(&panels.at(id).definition.content)) {
                PanelCanvas canvas(dc, body);
                surface->paint(canvas, body.w, body.h, palette);
            }
        } else {
            label(dc, body, L"Перетащите вкладку сюда", palette.muted, DT_CENTER);
        }
        RestoreDC(dc, saved);
    }
    Rect footer{0, window.h - footerHeight, window.w, footerHeight};
    const auto footerBounds=native(footer);
    if (RectVisible(dc,&footerBounds)) {
        fill(dc, footer, palette.raised);
        footer.x += 10;
        footer.w -= 20;
        SIZE extent{};
        GetTextExtentPoint32W(dc,dockHint.text.c_str(),int(dockHint.text.size()),&extent);
        const wchar_t* hint = (extent.cx>footer.w ? dockHint.compact : dockHint.text).c_str();
        if (drag.over == &h && drag.target) hint = dockAction(drag.zone);
        else if (drag.from == &h && drag.canDetach) hint = L"Отпустите, чтобы открыть вкладку в отдельном окне";
        label(dc, footer, hint, palette.muted);
    }
    SelectObject(dc, oldFont);
    DeleteObject(font);
}

void redraw(Host* h) {
    if (h && h->hwnd) InvalidateRect(h->hwnd, nullptr, FALSE);
}

void showHost(const Host& h, int command);

void syncHostVisibility(Host& h) {
    if (!h.keepWhenEmpty && !h.root.hasVisiblePanels()) {
        if (IsWindowVisible(h.hwnd)) {
            // Some window managers discard the normal placement as soon as a
            // maximized overlapped window is hidden. Capture it while visible.
            h.hiddenFrame = captureFrame(h.hwnd);
            if (h.hiddenFrame) h.startMaximized = h.hiddenFrame->maximized;
            ShowWindow(h.hwnd, SW_HIDE);
        }
    } else if (!IsWindowVisible(h.hwnd)) {
        showHost(h, SW_SHOWNOACTIVATE);
        h.hiddenFrame.reset();
    }
}

// Track focus only inside embedded forms. A tree can take focus before
// its selection callback asks the workspace to switch document tabs.
static LRESULT CALLBACK trackPanelFocus(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR key,DWORD_PTR data) {
    auto& last=*reinterpret_cast<HWND*>(data);
    if (msg==WM_SETFOCUS) last=w;
    if (msg==WM_NCDESTROY) {
        if (last==w) last=nullptr;
        RemoveWindowSubclass(w,trackPanelFocus,key);
    }
    return DefSubclassProc(w,msg,wp,lp);
}

static BOOL CALLBACK watchPanelControl(HWND w,LPARAM data) {
    if (GetWindowLongPtrW(w,GWL_STYLE)&WS_TABSTOP)
        SetWindowSubclass(w,trackPanelFocus,1,static_cast<DWORD_PTR>(data));
    return TRUE;
}

void Session::mountPanels(Host& h, Node& node) {
    if (node.first) {
        mountPanels(h, *node.first);
        if (!failed) mountPanels(h, *node.second);
        return;
    }
    for (PanelId id : node.tabs) {
        auto& panel = panels.at(id);
        auto* form = std::get_if<ui::Form>(&panel.definition.content);
        if (form && !panel.view) {
            auto content = *form;
            // A single OLE target can arbitrate local and workspace offers.
            if (callbacks.events->onFiles) content.onFiles={};
            if (content.title.empty()) content.title = panel.definition.title;
            if (theme) content.theme = h.theme;
            panel.view = ui::win32::embed(h.hwnd, std::move(content));
            if (!panel.view) { fail(); return; }
            EnumChildWindows(panel.view->window(),watchPanelControl,reinterpret_cast<LPARAM>(&panel.lastFocus));
        }
        HWND child = panel.child();
        if (!child && std::holds_alternative<NativePanel>(panel.definition.content)) {
            child = createNative(h.hwnd,panel);
            if (!child) { fail(); return; }
        }
        if (!child) continue;
        if (GetParent(child) != h.hwnd) {
            ShowWindow(child, SW_HIDE);
            if (!SetParent(child, h.hwnd)) { fail(); return; }
            if (theme && panel.view) panel.view->setTheme(h.theme);
        }
        if (node.active != id) ShowWindow(child, SW_HIDE);
    }
}

void Session::arrangePanels(Host& h) {
    std::vector<DockDivider> positions;
    for (const Area& a : areas(h, nullptr, &positions)) {
        if (!a.group->active) continue;
        HWND child = panels.at(a.group->active).child();
        if (!child) continue;
        const Rect r = a.bounds;
        const int x = physical(r.x, h.dpi), y = physical(r.y + tabHeight, h.dpi);
        SetWindowPos(child, nullptr, x, y, physical(r.x + r.w, h.dpi) - x,
                     std::max(0, physical(r.y + r.h, h.dpi) - y),
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_SHOWWINDOW);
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
    if (h.focusPanel) {
        Node* group = h.root.findPanel(h.focusPanel);
        if (!group || group->active != h.focusPanel) {
            cancelInput(h);
            h.keyboard.focus(nullptr); h.focusPanel = 0;
        }
    }
    mountPanels(h, h.root);
    if (failed) return;
    updateCaption(h);
    arrangePanels(h);
}

void Session::updateCaption(Host& h) {
    std::wstring caption;
    for (const Area& a : areas(h)) {
        if (!a.group->active) continue;
        if (!caption.empty()) caption += L" + ";
        caption += panels.at(a.group->active).definition.title;
    }
    if (!caption.empty() && !title.empty()) caption += L" — ";
    caption += title;
    SetWindowTextW(h.hwnd, caption.c_str());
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
    if (drag.closing || drag.reorder) redraw(drag.from);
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
    if (drag.closing) {
        const auto p=local(*drag.from,screen);
        const auto hit=hitTab(areas(*drag.from),p,112,tabHeight);
        const bool inside=hit.panel==drag.panel && tabCloseBounds(hit.bounds,true).contains(p);
        if (inside!=drag.closeInside) { drag.closeInside=inside; redraw(drag.from); }
        return;
    }
    if (!drag.moving) {
        UINT dpi = drag.from->dpi;
        if (std::abs(screen.x - drag.start.x) < GetSystemMetricsForDpi(SM_CXDRAG, dpi) &&
            std::abs(screen.y - drag.start.y) < GetSystemMetricsForDpi(SM_CYDRAG, dpi)) return;
        drag.moving = true;
        // A floating single-tab host is the item being dragged. Let native hit
        // testing see the window below it while the tab retains mouse capture.
        if (singleFloatingGroup(*drag.from) == drag.source) {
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
    PanelId reorder=0;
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
            const bool sides = a.group->visibleTabs() && (!own || a.group->visibleTabs() > 1);
            Rect body = a.bounds;
            body.y += tabHeight;
            body.h = std::max(0, body.h - tabHeight);
            if (own && p.y<body.y && !drag.caption && tabPolicy.reorderable(drag.panel)) {
                const auto tab=hitTab({a},p,112,tabHeight);
                if (tab.panel!=drag.panel && tabPolicy.reorderable(tab.panel)) reorder=tab.panel;
                canDetach=false;
                break;
            }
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
    if (drag.reorder!=reorder) { drag.reorder=reorder; redraw(drag.from); }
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
    if (!drag.caption) SetCursor(LoadCursorW(nullptr, target || drag.canDetach || drag.reorder ? IDC_SIZEALL : IDC_NO));
}


void Session::finishTransfer(Host& source, Host& destination) {
    updateTitle(destination);
    if (failed || &source == &destination) return;
    if (!source.keepWhenEmpty && !source.root.first && source.root.tabs.empty()) {
        DestroyWindow(source.hwnd);
    } else {
        updateTitle(source);
        syncHostVisibility(source);
    }
}

void Session::finishDrag(POINT screen) {
    if (!drag.from) return;
    if (!drag.caption) trackDrag(screen);
    const Drag done = drag;
    cancelDrag();
    if (done.closing) {
        if (done.closeInside) setVisible(done.panel,false);
        return;
    }
    if (done.reorder) {
        tabPolicy.move(*done.source,done.panel,done.reorder);
        redraw(done.from);
        return;
    }
    if (!done.moving && !done.caption && tabPolicy.reorderable(done.panel)) {
        if (done.source->active!=done.panel) {
            done.from->keyboard.focus(nullptr);
            done.from->focusPanel=0;
            done.source->active=done.panel;
            updateTitle(*done.from);
        }
        return;
    }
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

bool Session::popup(Host& target,ui::MenuPoint screen,const ui::MenuItems& items,const ui::MenuActions& actions) {
    HMENU menu=CreatePopupMenu();
    if (!menu) return false;
    WinCommandMenu tracking;
    if (!tracking.append(menu,items,actions)) { DestroyMenu(menu); return false; }
    tracking.applyBackground(menu,target.appearance.colors.raised);
    const HWND owner=target.hwnd;
    SetForegroundWindow(owner);
    target.trackingMenu=&tracking;
    const UINT choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,
                                     screen.x,screen.y,0,owner,nullptr);
    for (auto& host:hosts) if (host.hwnd==owner) host.trackingMenu=nullptr;
    DestroyMenu(menu);
    if (choice) detail::invokeMenu(actions,static_cast<int>(choice));
    return true;
}

Session::Location Session::locate(PanelId id) {
    if (running && !failed && panels.count(id)) {
        for (Host& h : hosts) {
            if (!h.hwnd) continue;
            if (Node* group = h.root.findPanel(id)) return {&h, group};
        }
    }
    return {};
}

bool Session::redrawSurface(PanelId id,std::optional<SurfaceRect> region) {
    if (!layoutReady || quitRequested) return false;
    auto [host,group]=locate(id);
    if (!host || group->active!=id || !IsWindowVisible(host->hwnd) || IsIconic(host->hwnd)) return false;
    auto& panel=panels.at(id);
    if (!std::holds_alternative<Surface>(panel.definition.content)) return false;
    for (const auto& area:areas(*host)) {
        if (area.group!=group) continue;
        const auto r=area.bounds;
        const Rect body{r.x,r.y+tabHeight,r.w,r.h-tabHeight};
        const int left=physical(body.x,host->dpi),top=physical(body.y,host->dpi);
        const Rect pixels{left,top,physical(r.x+r.w,host->dpi)-left,physical(r.y+r.h,host->dpi)-top};
        const auto damage=damagePixels(region,body,pixels,host->dpi/96.);
        if (!damage) return false;
        const auto dirty=native(*damage);
        if (!InvalidateRect(host->hwnd,&dirty,FALSE)) return false;
        ++panel.repaintSerial;
        return true;
    }
    return false;
}

void Session::press(Host& h, POINT screen, bool doubleClick) {
    const Point p = local(h, screen);
    const auto hit=hitTab(areas(h),p,112,tabHeight);
    if (hit.panel && tabCloseBounds(hit.bounds,tabPolicy.enabled(hit.panel,menuPanels)).contains(p)) {
        if (!doubleClick) {
            drag={&h,nullptr,hit.panel,screen};
            drag.closing=drag.closeInside=true;
            SetCapture(h.hwnd);
            redraw(&h);
        }
        return;
    }
    // Keep the native editor focused until we know this was a click, not a reorder.
    if (hit.panel && !doubleClick && tabPolicy.reorderable(hit.panel)) {
        drag={&h,h.root.findPanel(hit.panel),hit.panel,screen};
        SetCapture(h.hwnd);
        return;
    }
    // Closing a background tab preserves the current editor's keyboard focus.
    if (hit.panel) { h.keyboard.focus(nullptr);h.focusPanel=0; }
    SetFocus(h.hwnd);
    for (const Area& a : areas(h)) {
        if (!a.bounds.contains(p)) continue;
        int index = 0;
        for (const PanelId panel : a.group->tabs) {
            if (a.group->hidden.count(panel)) continue;
            const auto tab=tabBounds(a,index++,112,tabHeight);
            if (!tab.contains(p)) continue;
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
            if (surface && surface->onPress) dispatchSurface(a.group->active,[&] {
                surface->onPress(p.x-a.bounds.x,p.y-a.bounds.y-tabHeight,a.bounds.w,a.bounds.h-tabHeight);
                return true;
            });
        }
        return;
    }
}

POINT screenPoint(HWND hwnd, LPARAM packed) {
    POINT p{GET_X_LPARAM(packed), GET_Y_LPARAM(packed)};
    ClientToScreen(hwnd, &p);
    return p;
}

void Session::cancelInput(Host& h) {
    const auto id = h.capturedPanel;
    if (!id) return;
    h.capturedPanel = 0;
    h.capturedButton = MouseButton::none;
    if (GetCapture() == h.hwnd) ReleaseCapture();
    auto& surface = std::get<Surface>(panels.at(id).definition.content);
    dispatchSurface(id,[&]{ surface.onInput({InputKind::cancel}); return true; });
}

bool Session::surfaceInput(Host& h, SurfaceInput event, POINT screen) {
    const bool down = event.kind == InputKind::down || event.kind == InputKind::doubleClick;
    if (down && h.capturedPanel) return true;
    const PanelId target = event.kind == InputKind::key ? h.focusPanel : h.capturedPanel;
    if (event.kind == InputKind::key && !target) return false;
    const Point p = local(h, screen);
    for (const auto& a : areas(h)) {
        const auto id = a.group->active;
        if (!id || (target && id != target)) continue;
        const Rect body{a.bounds.x, a.bounds.y + tabHeight, a.bounds.w, a.bounds.h - tabHeight};
        if (!target && !body.contains(p)) continue;
        auto* surface = std::get_if<Surface>(&panels.at(id).definition.content);
        if (!surface || (!surface->onInput && !surface->onKeyboard)) return false;
        event.x = p.x - body.x;
        event.y = p.y - body.y;
        event.width = body.w;
        event.height = body.h;
        event.ctrl = GetKeyState(VK_CONTROL) < 0;
        event.shift = GetKeyState(VK_SHIFT) < 0;
        if (down) {
            event.spaceDown=GetKeyState(VK_SPACE)<0;
            SetFocus(h.hwnd);
            const auto previous=h.focusPanel;
            h.focusPanel=id;
            if (h.keyboard.focus(surface)) {
                if (previous!=id) redrawSurface(previous);
                redrawSurface(id);
            }
            h.keyboard.pointerDown(event.spaceDown);
        }
        if (!surface->onInput) return false;
        if (event.kind == InputKind::up && h.capturedPanel && event.button != h.capturedButton) return true;
        const bool consumed = dispatchSurface(id,[&]{return surface->onInput(event);});
        if (down && consumed && h.hwnd && h.focusPanel == id) {
            h.capturedPanel = id;
            h.capturedButton = event.button;
            SetCapture(h.hwnd);
        }
        if (event.kind == InputKind::up && h.capturedPanel) {
            h.capturedPanel = 0;
            h.capturedButton = MouseButton::none;
            if (GetCapture() == h.hwnd) ReleaseCapture();
        }
        return consumed;
    }
    return false;
}

Key surfacePosition(unsigned scan) {
    switch (scan) {
    case 0x1a: return Key::leftBracket;
    case 0x1b: return Key::rightBracket;
    case 0x0c: return Key::minus;
    case 0x0d: return Key::equal;
    case 0x4e: return Key::keypadAdd;
    case 0x4a: return Key::keypadSubtract;
    case 0x39: return Key::space;
    default: return Key::none;
    }
}

Key surfaceKey(WPARAM key) {
    if ((key >= 'A' && key <= 'Z') || (key>='0' && key<='9') || (key>=VK_F1 && key<=VK_F12)) return static_cast<Key>(key);
    switch (key) {
    case VK_ESCAPE: return Key::escape;
    case VK_DELETE: return Key::erase;
    case VK_INSERT: return Key::insert;
    case VK_PRIOR: return Key::pageUp;
    case VK_NEXT: return Key::pageDown;
    case VK_SHIFT: return Key::shift;
    case VK_MENU: return Key::alt;
    case VK_CONTROL: return Key::control;
    case VK_LWIN: case VK_RWIN: return Key::meta;
    case VK_LEFT: return Key::left;
    case VK_RIGHT: return Key::right;
    case VK_UP: return Key::up;
    case VK_DOWN: return Key::down;
    case VK_HOME: return Key::home;
    case VK_RETURN: return Key::enter;
    case VK_END: return Key::end;
    case VK_OEM_4: return Key::leftBracket;
    case VK_OEM_6: return Key::rightBracket;
    case VK_OEM_MINUS: return Key::minus;
    case VK_OEM_PLUS: return Key::equal;
    case VK_ADD: return Key::keypadAdd;
    case VK_SUBTRACT: return Key::keypadSubtract;
    case VK_SPACE: return Key::space;
    case VK_TAB: return Key::tab;
    case VK_BACK: return Key::backspace;
    default: return Key::none;
    }
}

void Session::closeHost(Host& closing) {
    if (quitRequested) return;
    const bool lastVisible = std::none_of(hosts.begin(), hosts.end(), [&](const Host& h) {
        return &h != &closing && h.hwnd && IsWindowVisible(h.hwnd);
    });
    const bool exits=closing.keepWhenEmpty && (!layoutFile.empty() || lastVisible);
    const auto decision=callbacks.decide({closing.keepWhenEmpty ? CloseSource::primaryWindow : CloseSource::floatingWindow,exits});
    if (decision==CloseDecision::cancel) return;
    cancelDrag();
    // resetLayout or dockPanel may already have destroyed this host in onCloseRequest.
    if (closing.hwnd) cancelInput(closing);
    if (exits || decision==CloseDecision::exitWorkspace) {
        quitRequested = true;
        PostThreadMessageW(GetCurrentThreadId(), WM_NULL, 0, 0);
        return;
    }
    if (!closing.hwnd) return;
    for (Host& other : hosts) {
        if (&other == &closing || !other.hwnd) continue;
        Node& target = *areas(other).front().group;
        auto merge = [&](auto& visit, const Node& n) -> void {
            if (n.first) { visit(visit, *n.first); visit(visit, *n.second); return; }
            target.tabs.insert(target.tabs.end(), n.tabs.begin(), n.tabs.end());
            target.hidden.insert(n.hidden.begin(), n.hidden.end());
        };
        merge(merge, closing.root);
        if (!target.active) target.active = target.firstVisibleTab();
        if (closing.keepWhenEmpty) other.keepWhenEmpty = true;
        updateTitle(other);
        syncHostVisibility(other);
        break;
    }
    DestroyWindow(closing.hwnd);
}

bool Session::saveLayout() const {
    std::vector<WindowSnapshot> windows;
    for (const Host& h : hosts) if (h.hwnd) {
        auto frame = h.hiddenFrame ? h.hiddenFrame : captureFrame(h.hwnd);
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
        if (!SetPropW(hwnd,L"XnWidgets.WorkspaceHost",h)) return FALSE;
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
        if (HMENU bar=GetMenu(hwnd); bar && !appMenus.empty()) {
            h->appBar.applyBackground(bar,h->appearance.colors.raised);
            DrawMenuBar(hwnd);
        }
        ui::win32::applyCaption(hwnd, h->appearance);
        redraw(h);
    }
    switch (msg) {
    case workspaceCommandMessage:
        if (layoutReady && !quitRequested) commands.invoke(static_cast<int>(wp));
        return 0;
    case WM_INITMENUPOPUP:
        if (!HIWORD(lp)) h->appBar.refresh(reinterpret_cast<HMENU>(wp),menuActions);
        break;
    case WM_MENUCOMMAND:
        if (auto* e=h->appBar.item(reinterpret_cast<HMENU>(lp),int(wp)); e && e->id) {
            invokeMenu(menuActions,e->id); return 0;
        }
        break;
    case WM_MEASUREITEM: {
        auto& m=*reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
        if ((h->trackingMenu && h->trackingMenu->measure(hwnd,m)) || h->appBar.measure(hwnd,m)) return TRUE;
        break;
    }
    case WM_COMMAND:
        if (!lp && !menuTitle.empty()) {
            const auto command = LOWORD(wp);
            if (command > 0 && command <= menuPanels.size()) {
                const auto id = menuPanels[command - 1];
                setVisible(id, !isVisible(id));
                return 0;
            }
            if (command == menuPanels.size() + 1) { resetLayout(); return 0; }
        }
        break;
    case WM_CONTEXTMENU: {
        if (reinterpret_cast<HWND>(wp) != hwnd) break;
        POINT at{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        const bool keyboard = at.x == -1 && at.y == -1;
        for (const auto& a : areas(*h)) {
            const auto id = a.group->active;
            if (!id || (keyboard && id != h->focusPanel)) continue;
            auto* surface = std::get_if<Surface>(&panels.at(id).definition.content);
            if (!surface || !surface->contextMenu) continue;
            const Rect body{a.bounds.x, a.bounds.y+tabHeight, a.bounds.w, a.bounds.h-tabHeight};
            if (keyboard) {
                at = {physical(body.x+body.w/2,h->dpi), physical(body.y+body.h/2,h->dpi)};
                ClientToScreen(hwnd, &at);
            }
            const auto p = local(*h,at);
            if (!body.contains(p)) continue;
            auto actions = surface->contextMenu(p.x-body.x,p.y-body.y);
            if (actions.empty() || h->trackingMenu) return 0;
            ui::MenuItems items;
            for (const auto& action : actions)
                items.push_back(ui::MenuEntry::command(int(items.size()+1),action.title,action.icon));
            h->focusPanel = id;
            popup(*h,{int(at.x),int(at.y)},items,{
                [&,id](int choice) { dispatchSurface(id,[&]{actions[choice-1].invoke();return true;}); },
                [&](int choice) {
                    const bool enabled=choice>0 && size_t(choice)<=actions.size() && actions[choice-1].invoke;
                    return ui::MenuState{enabled,false};
                }});
            return 0;
        }
        break;
    }
    case WM_DRAWITEM: {
        const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if ((h->trackingMenu && h->trackingMenu->draw(hwnd,item,h->appearance.colors)) ||
            h->appBar.draw(hwnd,item,h->appearance.colors)) return TRUE;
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
        // The bounding rectangle alone can span a third, untouched pane.
        auto region=CreateRectRgn(0,0,0,0);
        const bool complex=region && GetUpdateRgn(hwnd,region,FALSE)==COMPLEXREGION;
        PAINTSTRUCT ps;
        HDC screen = BeginPaint(hwnd, &ps);
        h->buffer.present(hwnd,screen,ps.rcPaint,[&](HDC dc) {
            if (complex) ExtSelectClipRgn(dc,region,RGN_AND);
            paint(*h,dc);
        });
        EndPaint(hwnd, &ps);
        if (region) DeleteObject(region);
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
        if (wp == HTCAPTION && singleFloatingGroup(*h))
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
                Node* group = singleFloatingGroup(*h);
                if (!group) break;
                drag = {h, group, group->active, *h->captionGrab};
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
    case WM_MBUTTONDOWN:
    case WM_RBUTTONDOWN: {
        SurfaceInput e{msg == WM_LBUTTONDBLCLK ? InputKind::doubleClick : InputKind::down};
        e.button = msg == WM_MBUTTONDOWN ? MouseButton::middle : msg == WM_RBUTTONDOWN ? MouseButton::secondary : MouseButton::primary;
        cancelDrag();
        if (surfaceInput(*h, e, screenPoint(hwnd, lp))) return 0;
        if (e.button != MouseButton::primary) break;
        press(*h, screenPoint(hwnd, lp), msg == WM_LBUTTONDBLCLK);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (drag.from == h && !drag.caption) trackDrag(screenPoint(hwnd, lp));
        else if (!drag.from) surfaceInput(*h, {InputKind::move}, screenPoint(hwnd, lp));
        return 0;
    case WM_LBUTTONUP:
    case WM_MBUTTONUP:
    case WM_RBUTTONUP: {
        if (drag.closing && msg!=WM_LBUTTONUP) return 0;
        SurfaceInput e{InputKind::up};
        e.button = msg == WM_MBUTTONUP ? MouseButton::middle : msg == WM_RBUTTONUP ? MouseButton::secondary : MouseButton::primary;
        if (!drag.from && surfaceInput(*h, e, screenPoint(hwnd, lp))) return 0;
        if (msg == WM_RBUTTONUP) break;
        if (drag.from == h && !drag.caption) finishDrag(screenPoint(hwnd, lp));
        return 0;
    }
    case WM_MOUSEWHEEL: {
        SurfaceInput e{InputKind::wheel};
        e.wheel = double(GET_WHEEL_DELTA_WPARAM(wp)) / WHEEL_DELTA;
        if (surfaceInput(*h, e, {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)})) return 0;
        break;
    }
    case WM_CHAR:
        if (h->keyboard.active()) {
            wchar_t ch=wchar_t(wp);
            if (ch>=0xd800 && ch<=0xdbff) {h->lead=ch;return 0;}
            KeyboardEvent text{KeyboardKind::text};
            if (h->lead && ch>=0xdc00 && ch<=0xdfff) text.text+=h->lead;
            h->lead=0; text.text+=ch;
            if (dispatchSurface(h->focusPanel,[&]{return h->keyboard.send(text);})) return 0;
        }
        break;
    case WM_KEYUP: case WM_SYSKEYUP:
    case WM_SYSKEYDOWN: case WM_KEYDOWN: {
        const bool up=msg==WM_KEYUP || msg==WM_SYSKEYUP;
        unsigned scan=(unsigned(lp)>>16)&511;
        if (!scan) scan=512+unsigned(wp);
        if (dispatchSurface(h->focusPanel,[&]{return h->keyboard.send({up?KeyboardKind::release:KeyboardKind::press,surfaceKey(wp),scan,
            GetKeyState(VK_CONTROL)<0,GetKeyState(VK_SHIFT)<0,GetKeyState(VK_MENU)<0,
            GetKeyState(VK_LWIN)<0 || GetKeyState(VK_RWIN)<0,{},surfacePosition(scan)});})) return 0;
        if (up || msg==WM_SYSKEYDOWN) break;
        if (wp == VK_ESCAPE && h->capturedPanel) { cancelInput(*h); return 0; }
        SurfaceInput e{InputKind::key};
        e.key = surfaceKey(wp);
        if (e.key != Key::none && surfaceInput(*h, e, {})) return 0;
        if (wp == VK_ESCAPE) cancelDrag();
        break;
    }
    case WM_SETFOCUS:
        if (h->focusPanel && h->keyboard.focus(std::get_if<Surface>(&panels.at(h->focusPanel).definition.content))) redrawSurface(h->focusPanel);
        break;
    case WM_KILLFOCUS:
        h->lead=0;
        if (h->keyboard.focus(nullptr)) redrawSurface(h->focusPanel);
        cancelInput(*h);
        break;
    case WM_ACTIVATEAPP:
        if (!wp) {
            h->captionGrab.reset();
            cancelDrag();
        }
        break;
    case WM_CANCELMODE:
        cancelInput(*h);
        if (drag.from == h && drag.caption) h->captionGrab.reset();
        cancelDrag();
        break;
    case WM_CAPTURECHANGED:
        if (h->capturedPanel) cancelInput(*h);
        if (drag.from == h && !drag.caption) cancelDrag();
        break;
    case WM_CLOSE:
        closeHost(*h);
        return 0;
    case WM_QUERYENDSESSION:
        if (!systemClose) systemClose=callbacks.decide({CloseSource::system,true})!=CloseDecision::cancel;
        return *systemClose ? TRUE : FALSE;
    case WM_ENDSESSION:
        systemClose.reset();
        if (wp && layoutReady && h->keepWhenEmpty && !failed && !layoutFile.empty()) saveLayout();
        return 0;
    case WM_NCDESTROY:
        h->files.detach();
        RemovePropW(hwnd,L"XnWidgets.WorkspaceHost");
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        h->hwnd = nullptr;
        if (std::none_of(hosts.begin(), hosts.end(), [](const Host& w) { return w.hwnd; }))
            PostThreadMessageW(GetCurrentThreadId(), WM_NULL, 0, 0);
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

xn::detail::FileHit workspaceFileHit(HWND window,POINT screen) {
    auto* host=reinterpret_cast<Host*>(GetPropW(window,L"XnWidgets.WorkspaceHost"));
    if (!host || host->files.window!=window) return {};
    const auto& fallback=host->owner->callbacks.events->onFiles;
    const auto p=local(*host,screen);
    xn::detail::FileHit hit;
    for (auto& a:areas(*host)) {
        auto r=a.bounds;
        if (!r.contains(p) || p.y<r.y+tabHeight || !a.group->active) continue;
        auto& content=host->owner->panels.at(a.group->active).definition.content;
        if (auto* s=std::get_if<Surface>(&content)) hit.handler=&s->onFiles;
        else if (auto* f=std::get_if<ui::Form>(&content);f && fallback) hit.handler=&f->onFiles;
        hit.x=p.x-r.x;
        hit.y=p.y-r.y-tabHeight;
        break;
    }
    return hit.withHost(fallback,p.x,p.y);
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
    if ((!appMenus.empty() || !menuTitle.empty()) && !attachMenu(hwnd)) {
        DestroyWindow(hwnd);
        hosts.pop_back();
        return nullptr;
    }
    if (callbacks.events->onFiles || std::any_of(panels.begin(),panels.end(),[](auto& entry) {
        auto* s=std::get_if<Surface>(&entry.second.definition.content);
        return s && s->onFiles;
    })) h.files.attach(hwnd,[hwnd](int x,int y) { return workspaceFileHit(hwnd,{x,y}); });
    return &h;
}

bool Session::attachMenu(HWND window) {
    auto& h=hosts.back();
    HMENU bar=CreateMenu();
    if (!bar) return false;
    if (!h.appBar.append(bar,appMenus,{},true)) { DestroyMenu(bar); return false; }
    if (menuTitle.empty()) {
        h.appBar.applyBackground(bar,h.appearance.colors.raised);
        if (SetMenu(window,bar)) return true;
        DestroyMenu(bar); return false;
    }
    HMENU popup = CreatePopupMenu();
    if (!bar || !popup || !AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(popup), menuTitle.c_str())) {
        if (popup) DestroyMenu(popup);
        if (bar) DestroyMenu(bar);
        return false;
    }
    for (size_t i = 0; i < menuPanels.size(); ++i) {
        auto id = menuPanels[i];
        const UINT flags = MF_STRING | (isVisible(id) ? MF_CHECKED : MF_UNCHECKED);
        if (!AppendMenuW(popup, flags, i + 1, panels.at(id).definition.title.c_str())) {
            DestroyMenu(bar);
            return false;
        }
    }
    if (AppendMenuW(popup, MF_SEPARATOR, 0, nullptr) &&
        AppendMenuW(popup, MF_STRING, menuPanels.size() + 1, resetCaption.c_str())) {
        if (!appMenus.empty()) {
            h.viewLabels.reserve(menuPanels.size()+2);
            auto decorate=[&](HMENU menu,UINT pos,const std::wstring& label,bool heading=false) {
                h.viewLabels.push_back({0,label,{}});
                auto* entry=&h.viewLabels.back();
                h.appBar.entries.emplace(entry,WinCommandMenu::Style{heading,false});
                MENUITEMINFOW info{sizeof(info)};
                info.fMask=MIIM_FTYPE|MIIM_DATA;
                info.fType=MFT_OWNERDRAW;
                info.dwItemData=reinterpret_cast<ULONG_PTR>(entry);
                return SetMenuItemInfoW(menu,pos,TRUE,&info)!=FALSE;
            };
            bool styled=decorate(bar,UINT(appMenus.size()),menuTitle,true);
            for (UINT i=0;styled && i<menuPanels.size();++i)
                styled=decorate(popup,i,panels.at(menuPanels[i]).definition.title);
            if (!styled || !decorate(popup,UINT(menuPanels.size()+1),resetCaption)) { DestroyMenu(bar); return false; }
            h.appBar.applyBackground(bar,h.appearance.colors.raised);
        }
        if (SetMenu(window,bar)) return true;
    }
    DestroyMenu(bar);
    return false;
}

void Session::refreshMenus() {
    if (menuTitle.empty()) return;
    for (size_t i = 0; i < menuPanels.size(); ++i) {
        const UINT flag = isVisible(menuPanels[i]) ? MF_CHECKED : MF_UNCHECKED;
        for (auto& h : hosts) if (h.hwnd)
            CheckMenuItem(GetSubMenu(GetMenu(h.hwnd), int(appMenus.size())), static_cast<UINT>(i + 1), MF_BYCOMMAND | flag);
    }
}

bool Session::isVisible(PanelId id) {
    auto place = locate(id);
    return place.group && !place.group->hidden.count(id);
}

bool Session::setVisible(PanelId id, bool visible) {
    if (!layoutReady || quitRequested) return false;
    if (!visible && isVisible(id) && !tabPolicy.allowClose(id)) return false;
    // A modal decision can pump messages. Resolve the location again afterwards.
    if (quitRequested) return false;
    auto [host, group] = locate(id);
    if (!group) return false;
    if (visible == !group->hidden.count(id)) return true;
    cancelDrag();
    cancelInput(*host);
    if (visible || host->focusPanel==id) {host->keyboard.focus(nullptr);host->focusPanel=0;}
    group->setTabVisible(id,visible);
    updateTitle(*host);
    syncHostVisibility(*host);
    refreshMenus();
    return !failed;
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

std::vector<HMONITOR> currentMonitors() {
    std::vector<HMONITOR> monitors;
    EnumDisplayMonitors(nullptr, nullptr, collectMonitor, reinterpret_cast<LPARAM>(&monitors));
    const auto primary = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    auto first = std::find(monitors.begin(), monitors.end(), primary);
    if (first != monitors.end()) std::iter_swap(monitors.begin(), first);
    return monitors;
}

RECT initialBounds(const std::vector<HMONITOR>& monitors, size_t i, size_t count) {
    RECT work = workArea(monitors[i % monitors.size()]);
    if (count == 2 && monitors.size() == 1) {
        const LONG mid = work.left + (work.right - work.left) / 2;
        if (i == 0) work.right = mid;
        else work.left = mid;
    }
    RECT r = inset(work);
    const int offset = static_cast<int>((i / monitors.size()) % 8) * 20;
    if (count > 2) OffsetRect(&r, std::min<LONG>(offset, work.right - r.right),
                              std::min<LONG>(offset, work.bottom - r.bottom));
    return r;
}

void initialGroup(Host& host, const std::vector<PanelId>& tabs) {
    host.root = Node{};
    host.root.tabs = tabs;
    host.root.active = tabs.front();
}

bool Session::resetLayout() {
    if (!layoutReady || failed || quitRequested) return false;
    const auto monitors = currentMonitors();
    if (monitors.empty()) return false;
    cancelDrag();
    std::vector<Host*> previous;
    for (auto& h : hosts) if (h.hwnd) { cancelInput(h); h.keyboard.focus(nullptr); h.focusPanel = 0; previous.push_back(&h); }
    if (previous.empty()) return false;
    Host& main = *previous.front();
    std::vector<Host*> next{&main};
    for (size_t i = 1; i < initialWindows.size(); ++i) {
        auto* host = createHost(initialBounds(monitors, i, initialWindows.size()));
        if (!host) break;
        next.push_back(host);
    }
    const auto r = initialBounds(monitors, 0, initialWindows.size());
    if (next.size() == initialWindows.size()) {
        if (IsZoomed(main.hwnd) || IsIconic(main.hwnd)) ShowWindow(main.hwnd, SW_RESTORE);
        if (SetWindowPos(main.hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                         SWP_NOZORDER | SWP_NOACTIVATE)) {
            main.startMaximized = false;
            main.keepWhenEmpty = true;
            for (size_t i = 0; i < next.size(); ++i) {
                initialGroup(*next[i], initialWindows[i]);
                updateTitle(*next[i]);
                if (failed) return false;
            }
            // All live forms have been reparented before their old windows are destroyed.
            for (Host* host : previous) if (host != &main) DestroyWindow(host->hwnd);
            for (Host* host : next) syncHostVisibility(*host);
            refreshMenus();
            return true;
        }
    }
    for (Host* host : next) if (host != &main) DestroyWindow(host->hwnd);
    return false;
}

void showHost(const Host& h, int command) {
    const bool maximize = h.startMaximized && (command == SW_SHOWNORMAL || command == SW_SHOWNOACTIVATE ||
                                               command == SW_SHOWDEFAULT || command == SW_SHOW);
    ShowWindow(h.hwnd, maximize ? SW_SHOWMAXIMIZED : command);
    // On the first ShowWindow the shell can substitute its own normal show command.
    if (maximize && IsWindowVisible(h.hwnd) && !IsIconic(h.hwnd) && !IsZoomed(h.hwnd)) ShowWindow(h.hwnd, SW_MAXIMIZE);
}

int Session::run(std::vector<std::vector<PanelId>> windows, const WorkspaceEvents& events) {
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

    const auto monitors = currentMonitors();
    if (monitors.empty()) return 1;

    running = true;
    callbacks.events=&events; systemClose.reset();
    failed = false;
    quitRequested = false;
    initialWindows = std::move(windows);
    auto saved = layoutFile.empty() ? std::vector<WindowLayout>{} : loadLayout(layoutFile, order);
    const size_t count = saved.empty() ? initialWindows.size() : saved.size();
    for (size_t i = 0; i < count; ++i) {
        auto monitor = saved.empty() ? monitors[i % monitors.size()] : savedMonitor(saved[i].frame, monitors);
        RECT r = saved.empty() ? initialBounds(monitors, i, count) : inset(workArea(monitor));
        Host* h = createHost(r);
        if (!h) { failed = true; break; }
        h->keepWhenEmpty = i == 0;
        if (saved.empty()) {
            initialGroup(*h, initialWindows[i]);
        } else {
            if (!positionWindow(h->hwnd, monitor, saved[i].frame)) { failed = true; break; }
            h->startMaximized = saved[i].frame.maximized;
            h->root = std::move(saved[i].root);
            if (!h->keepWhenEmpty && !h->root.hasVisiblePanels()) h->hiddenFrame = saved[i].frame;
        }
        updateTitle(*h);
        if (failed) break;
    }
    HHOOK keys=nullptr;
    if (!failed && (!commands.empty() || events.onShortcut)) {
        keys=SetWindowsHookExW(WH_GETMESSAGE,workspaceKeys,nullptr,GetCurrentThreadId());
        if (!keys) fail();
    }
    if (!failed) {
        layoutReady = true;
        refreshMenus();
        for (Host& h : hosts) if (!h.keepWhenEmpty && h.root.hasVisiblePanels()) showHost(h, SW_SHOWNOACTIVATE);
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        GetStartupInfoW(&startup);
        showHost(hosts.front(), startup.dwFlags & STARTF_USESHOWWINDOW ? startup.wShowWindow : SW_SHOWNORMAL);
        if (events.onOpened) events.onOpened();
    }

    HWND clock = nullptr;
    if (!failed && (events.onTick || std::any_of(panels.begin(),panels.end(),[](const auto& entry) {
        return std::holds_alternative<NativePanel>(entry.second.definition.content);
    }))) {
        clock = CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
        if (!clock || !SetWindowSubclass(clock,clockProc,1,reinterpret_cast<DWORD_PTR>(this)) ||
            !SetTimer(clock,1,std::max(1u,events.frameIntervalMs),nullptr)) fail();
    }
    MSG msg{};
    int result = 0;
    while (!failed && !quitRequested) {
        hosts.remove_if([](const Host& h) { return !h.hwnd; });
        if (hosts.empty()) break;
        const BOOL received = GetMessageW(&msg, nullptr, 0, 0);
        if (received <= 0) { result = received < 0 ? 1 : static_cast<int>(msg.wParam); break; }
        if (msg.message==WM_KEYDOWN && msg.wParam==VK_ESCAPE && drag.from && !drag.caption &&
            (drag.closing || tabPolicy.reorderable(drag.panel))) {
            cancelDrag();
            continue;
        }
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
    if (keys) UnhookWindowsHookEx(keys);
    if (clock) DestroyWindow(clock);
    cancelDrag();
    if (layoutReady && !failed && !result && events.onClosing) events.onClosing();
    if (!failed && !result && !layoutFile.empty() && !saveLayout()) failed = true;
    layoutReady = false;
    for (Host& h : hosts) if (h.hwnd) { cancelInput(h); h.keyboard.focus(nullptr); DestroyWindow(h.hwnd); }
    for (auto& entry : panels) entry.second.view.reset();
    hosts.clear();
    callbacks.events=nullptr;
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

bool Workspace::setCaptions(const WorkspaceCaptions& captions) {
    auto& s=*session_;
    if (!s.layoutReady || !detail::validCaptions(captions,!s.menuTitle.empty(),s.panels)) return false;
    s.title=captions.title;
    if (captions.dockHint) s.dockHint=*captions.dockHint;
    s.menuTitle=captions.viewMenu;
    s.resetCaption=captions.resetLayout;
    for (const auto& [id,title] : captions.panels) {
        auto& panel=s.panels.at(id);
        panel.definition.title=title;
        if (panel.view && std::get<ui::Form>(panel.definition.content).title.empty())
            SetWindowTextW(panel.child(),title.c_str());
    }
    for (auto& host : s.hosts) if (host.hwnd) {
        s.updateCaption(host);
        if (HMENU bar=GetMenu(host.hwnd); bar && !s.menuTitle.empty()) {
            auto rename=[](HMENU menu, UINT position, const std::wstring& text) {
                MENUITEMINFOW info{sizeof(info)};
                info.fMask=MIIM_STRING;
                info.dwTypeData=const_cast<wchar_t*>(text.c_str());
                SetMenuItemInfoW(menu,position,TRUE,&info);
            };
            const auto viewPosition=static_cast<UINT>(s.appMenus.size());
            auto menu=GetSubMenu(bar,viewPosition);
            if (!host.viewLabels.empty()) {
                host.viewLabels.front().caption=s.menuTitle;
                for (size_t i=0;i<s.menuPanels.size();++i)
                    host.viewLabels[i+1].caption=s.panels.at(s.menuPanels[i]).definition.title;
                host.viewLabels.back().caption=s.resetCaption;
            }
            rename(bar,viewPosition,s.menuTitle);
            for (UINT i=0;i<s.menuPanels.size();++i)
                rename(menu,i,s.panels.at(s.menuPanels[i]).definition.title);
            rename(menu,static_cast<UINT>(s.menuPanels.size()+1),s.resetCaption);
            DrawMenuBar(host.hwnd);
        }
        InvalidateRect(host.hwnd,nullptr,FALSE);
    }
    return true;
}

bool Workspace::setMenuBar(ui::MenuItems menus,ui::MenuActions actions) {
    auto& s=*session_;
    if (s.running || (!menus.empty() && !actions.invoke) || !detail::validMenu(menus,true)) return false;
    s.appMenus=std::move(menus);
    s.menuActions=std::move(actions);
    return true;
}
bool Workspace::showMenu(PanelId panel,ui::MenuPoint screen,ui::MenuItems items,ui::MenuActions actions) {
    auto& s=*session_;
    auto place=s.locate(panel);
    if (!s.layoutReady || !place.host || place.group->active!=panel || !IsWindowVisible(place.host->hwnd) ||
        IsIconic(place.host->hwnd) || place.host->trackingMenu || !actions.invoke || items.empty() ||
        !detail::validMenu(items)) return false;
    return s.popup(*place.host,screen,items,actions);
}
bool Workspace::setViewMenu(std::wstring title, std::vector<PanelId> panels, std::wstring resetCaption) {
    if (session_->running || !detail::validViewMenu(title, panels, resetCaption, session_->panels))
        return false;
    session_->menuTitle = std::move(title);
    session_->menuPanels = std::move(panels);
    session_->resetCaption = std::move(resetCaption);
    return true;
}

bool Workspace::isPanelVisible(PanelId panel) const { return session_->isVisible(panel); }
bool Workspace::isPanelFloating(PanelId panel) const {
    const auto host = session_->locate(panel).host;
    return host && !host->keepWhenEmpty;
}
bool Workspace::activatePanel(PanelId id,FocusPolicy focus) {
    auto& s=*session_;
    auto [host,group]=s.locate(id);
    if (!s.layoutReady || s.quitRequested || s.drag.from || !group || group->hidden.count(id)) return false;
    if (group->active!=id) {
        group->active=id;
        s.updateTitle(*host);
    }
    // Showing a native viewport can call application code. Recheck before focusing.
    auto current=s.locate(id);
    if (s.quitRequested || !current.group || current.group->active!=id) return false;
    if (focus==FocusPolicy::preserve) return true;
    host=current.host;
    auto& panel=s.panels.at(id);
    if (IsIconic(host->hwnd)) ShowWindow(host->hwnd,SW_RESTORE);
    SetActiveWindow(host->hwnd);
    if (auto child=panel.child()) {
        if (GetFocus()==child || IsChild(child,GetFocus())) return true;
        HWND target=panel.lastFocus;
        if (!IsChild(child,target) || !IsWindowVisible(target) || !IsWindowEnabled(target))
            target=panel.view ? GetNextDlgTabItem(child,nullptr,FALSE) : nullptr;
        // WM_NEXTDLGCTL would select the entire text of an edit control.
        SetFocus(target ? target : child);
    } else {
        const auto previous=host->focusPanel;
        host->focusPanel=id;
        SetFocus(host->hwnd);
        if (host->keyboard.focus(std::get_if<Surface>(&panel.definition.content))) {
            if (previous!=id) s.redrawSurface(previous);
            s.redrawSurface(id);
        }
    }
    return true;
}

bool Workspace::setTabActions(PanelId id,TabActions actions) {
    if (session_->running || !session_->panels.count(id)) return false;
    session_->tabPolicy.actions[id]=std::move(actions);
    return true;
}
bool Workspace::setPanelTitle(PanelId id,std::wstring title) {
    auto& s=*session_;
    return setCaptions({s.title,s.menuTitle,s.resetCaption,{{id,std::move(title)}},{}});
}
TabGroup Workspace::tabGroup(PanelId id) const {
    return detail::visibleGroup(session_->locate(id).group);
}
bool Workspace::moveTab(PanelId id,PanelId target) {
    auto [host,node]=session_->locate(id);
    if (!node || session_->drag.from || !session_->tabPolicy.move(*node,id,target)) return false;
    detail::redraw(host);
    return true;
}
bool Workspace::setPanelClosable(PanelId panel,bool closable) {
    if (session_->running || !session_->panels.count(panel)) return false;
    session_->tabPolicy.overrides[panel]=closable;
    return true;
}
bool Workspace::setPanelVisible(PanelId panel, bool visible) { return session_->setVisible(panel, visible); }
bool Workspace::resetLayout() { return session_->resetLayout(); }
bool Workspace::requestClose() {
    return session_->exit(CloseSource::application);
}
bool Workspace::setCommands(std::vector<WorkspaceCommand> commands) {
    return !session_->running && session_->commands.set(std::move(commands));
}

bool Workspace::setLayoutFile(std::filesystem::path path) {
    return !session_->running && detail::configureLayoutPath(session_->layoutFile, std::move(path));
}

bool Workspace::addPanel(Panel panel) {
    if (session_->running || panel.id <= 0 || panel.title.empty() || session_->panels.count(panel.id)) return false;
    if (auto* form = std::get_if<ui::Form>(&panel.content)) {
        if (!form->menus.empty() || !std::isfinite(form->scale) || form->scale <= 0) return false;
    } else if (auto* surface = std::get_if<Surface>(&panel.content); surface && !surface->paint) return false;
    const auto id = panel.id;
    session_->panels.emplace(id, detail::RegisteredPanel{std::move(panel), {}});
    session_->order.push_back(id);
    return true;
}

int Workspace::run(std::vector<std::vector<PanelId>> windows) { return run(std::move(windows),{}); }
int Workspace::run(std::vector<std::vector<PanelId>> windows, const WorkspaceEvents& events) {
    return session_->run(std::move(windows),events);
}

bool Workspace::dockPanel(PanelId panel, PanelId target, Placement placement) {
    const auto from = session_->locate(panel), to = session_->locate(target);
    if (!from.host || !to.host || from.group->hidden.count(panel) || to.group->hidden.count(target) || panel == target) return false;
    session_->cancelDrag();
    if (!movePanel(from.host->root, *from.group, panel, *to.group, placement)) return false;
    session_->finishTransfer(*from.host, *to.host);
    return !session_->failed;
}

bool Workspace::floatPanel(PanelId panel) {
    const auto from = session_->locate(panel);
    if (!from.host || from.group->hidden.count(panel) ||
        (!from.host->keepWhenEmpty && !from.host->root.first && from.group->tabs.size() == 1)) return false;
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

bool Workspace::repaint(PanelId id) { return session_->redrawSurface(id); }
bool Workspace::repaint(PanelId id,SurfaceRect rect) { return session_->redrawSurface(id,rect); }

void Workspace::repaint() {
    for (auto& h : session_->hosts) detail::redraw(&h);
}

} // namespace xn::dock
