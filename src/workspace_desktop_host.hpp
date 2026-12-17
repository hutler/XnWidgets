#pragma once

#include "dock_layout_file.hpp"
#include "command_menu.hpp"
#include "dock_overlay_desktop.hpp"
#include "dock_tab.hpp"
#include "desktop_host.hpp"
#include <optional>
#include <map>
#include "xn/native_panel.hpp"
#include "xn/surface.hpp"
#include "xn/ui.hpp"
#include <chrono>
#include <functional>
#include <string>

namespace xn::dock::detail {
struct DesktopTab {
    Rect bounds; PanelId panel; std::wstring title; bool active;
    Rect strip{}; // The first visible tab carries the full header bounds for its group.
    Rect close{};
    std::shared_ptr<const ui::Icon> icon;
};

struct ScreenPoint { double x, y; }; // AppKit global points can fall between logical pixels.
struct DesktopEvents {
    std::function<void(int)> close, resized;
    std::function<bool(int,Point)> press;
    // Both positions belong to the same event, even if the WM moves the host before dispatch.
    std::function<void(int host, Point local, ScreenPoint screen)> motion, release;
    std::function<bool()> cancel;
    std::function<bool(ui::Shortcut)> command;
    std::function<void()> quit;
    std::function<bool()> stopping;
};
// UI-thread bridge. Geometry uses the host's local drawing units. The viewport state uses pixels.
class DesktopHost {
public:
    DesktopEvents events;
    FileHandler onFiles;
    PanelId pressedClose=0;
    virtual void redrawTabs(int host)=0;
    std::map<PanelId,std::unique_ptr<desktop::Window>> formWindows;
    std::shared_ptr<const ui::SkinArtwork> artwork;
    std::wstring menuTitle;
    std::function<DesktopMenu()> viewMenu;
    ui::MenuItems appMenus;
    ui::MenuActions menuActions;
    ui::ThemeMode menuMode=ui::ThemeMode::system;
    bool hasMenus() const { return viewMenu || !appMenus.empty(); }
    virtual bool popup(PanelId, ui::MenuPoint, DesktopMenu)=0;
    virtual void syncViewMenu() = 0;
    virtual void setHostTitle(int id,const std::wstring& title) = 0;
    virtual void captionsChanged() { if (viewMenu) syncViewMenu(); }
    virtual ~DesktopHost() = default;
    virtual bool createHost(int id, const std::wstring& title) = 0;
    virtual void destroyHost(int id) = 0;
    virtual void showHost(int id, bool visible) = 0;
    virtual std::optional<WindowFrame> captureFrame(int id) const = 0;
    virtual bool positionHost(int id, const WindowFrame& frame) = 0;
    virtual Rect bounds(int id) const = 0;
    virtual int chromePixels(int logical) const { return logical; }
    virtual Point fromScreen(int id, ScreenPoint point) const = 0;
    // A single floating source can cover the receiving window. Reveal that receiver on hover.
    virtual int hostAt(ScreenPoint screen, int floatingSource) const = 0;
    virtual void overlay(int host, const DockOverlay& parts, const ui::Palette& palette) = 0;
    virtual void positionFloat(int host, ScreenPoint screen) = 0;
    virtual void tabs(int id, const std::vector<DesktopTab>& tabs) = 0;
    virtual bool createChild(PanelId panel, int host, Surface* surface, ui::Palette palette) = 0;
    virtual void place(PanelId panel, int host, Rect bounds, bool show) = 0;
    virtual void focusChild(PanelId panel)=0;
    virtual bool repaintSurface(PanelId panel,std::optional<SurfaceRect> region)=0;
    virtual NativeViewport state(PanelId panel) const = 0;
    virtual void destroyChild(PanelId panel) = 0;
    virtual void dispatchUntil(std::chrono::steady_clock::time_point deadline) = 0;
protected:
    // A slow frame can exhaust the time budget before the first event. In that case
    // serve a bounded batch of ready events without waiting for more input.
    bool canDispatch(unsigned handled, std::chrono::steady_clock::time_point deadline) const {
        return !(events.stopping && events.stopping()) &&
               (handled < 32 || std::chrono::steady_clock::now() < deadline);
    }
};
std::unique_ptr<DesktopHost> openDesktopHost();
}
