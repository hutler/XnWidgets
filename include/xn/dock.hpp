#pragma once

#include "xn/dock_placement.hpp"
#include "xn/native_panel.hpp"
#include "xn/surface.hpp"
#include "xn/ui.hpp"
#include <filesystem>
#include <variant>
#include <utility>

namespace xn::dock {

using PanelId = int;

struct Panel {
    PanelId id;
    std::wstring title;
    std::variant<ui::Form, Surface, NativePanel> content;
    std::shared_ptr<const ui::Icon> icon;
};

namespace detail { struct Session; }

enum class FocusPolicy { preserve, restore };

enum class CloseSource { primaryWindow, floatingWindow, application, system };
enum class CloseDecision { proceed, cancel, exitWorkspace };
struct CloseRequest {
    CloseSource source;
    bool exitsWorkspace; // Default behavior if the callback returns proceed.
};
struct WorkspaceCommand { ui::Shortcut shortcut; std::function<void()> invoke; };
struct WorkspaceEvents {
    std::function<void()> onOpened;  // Panels are mounted and the initial window layout has been applied.
    std::function<void()> onClosing; // Normal exit, while mounted controls can still be read.
    std::function<void()> onTick;    // UI thread, including when every viewport is hidden.
    unsigned frameIntervalMs = 16;  // Best effort. Rendering callbacks run only for visible native panels.
    // Called before any layout save or window teardown. Returning cancel keeps the session alive.
    std::function<CloseDecision(CloseRequest)> onCloseRequest;
    // UI thread before workspace commands. Ctrl/Alt plus A-Z or 0-9, or Escape (27).
    // Return true to consume, e.g. while recording a replacement shortcut.
    std::function<bool(ui::Shortcut)> onShortcut;
    // Local form/surface gets first refusal on enter. Fallback coordinates are
    // logical client units of the receiving window, including floating hosts.
    FileHandler onFiles;
};

struct TabActions {
    // Defer selection until mouse-up so dragging a background tab preserves focus.
    bool reorderable = false;
    // Before hiding via X, View or setPanelVisible(false). A veto leaves the tab mounted.
    // Window/application close requests still go to WorkspaceEvents::onCloseRequest.
    std::function<bool()> onCloseRequest;
};
struct TabGroup {
    std::vector<PanelId> tabs; // Visible IDs in display order.
    PanelId active = 0;
};

struct WorkspaceCaptions {
    std::wstring title, viewMenu, resetLayout;
    std::vector<std::pair<PanelId,std::wstring>> panels;
    // For hosts with a footer. The compact text replaces the hint if it does not fit.
    struct DockHint { std::wstring text, compact; };
    std::optional<DockHint> dockHint;
};
class Workspace {
public:
    // A supplied theme provider styles the host and all its panels. It is
    // queried on creation and on system settings/theme changes.
    explicit Workspace(std::wstring title, std::function<ui::Theme()> theme = {});
    ~Workspace();
    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;

    // Register before run(). IDs must be positive and unique. Forms use the same
    // widget tree and FormView interface as standalone windows on all desktop backends.
    // Panel forms use the host's menus.
    // FormView::close() requests closure of the containing native window.
    bool addPanel(Panel panel);

    // Before run(), opt in to restoring and saving the layout at this path.
    // Use stable panel IDs across launches. An empty path disables persistence.
    // With persistence, closing the first host saves all windows and ends run().
    // An unusable layout falls back to the initial windows passed to run().
    // A failed save makes run() return nonzero.
    bool setLayoutFile(std::filesystem::path path);

    // Install a View menu for each host (in the macOS menu bar for the active host).
    // Each listed registered panel gets a
    // checked visibility toggle; the last command restores the initial layout.
    // Call before run(). Captions are supplied by the application.
    bool setViewMenu(std::wstring title, std::vector<PanelId> panels, std::wstring resetCaption);

    // Before run(). Each top-level entry is a submenu. View, if configured, follows these menus.
    bool setMenuBar(ui::MenuItems menus, ui::MenuActions actions);
    // UI thread. The panel must be active and visible. True means tracking started.
    // Actions may be invoked after this call returns. Escape dismisses without invoking.
    bool showMenu(PanelId panel, ui::MenuPoint screen, ui::MenuItems items, ui::MenuActions actions);

    // Override the tab close button after addPanel() and before run(). By default
    // View menu panels have a close button. Closing hides the panel in place.
    // With a custom menu, use setPanelVisible(panel, true) to reopen it.
    bool setPanelClosable(PanelId panel, bool closable);
    bool setTabActions(PanelId panel, TabActions actions);
    // UI thread during run(). Query by any group member, including hidden ones.
    TabGroup tabGroup(PanelId panel) const;
    // Move to the visible slot occupied by target in the same group. Both tabs
    // must opt in. Does not select a tab or move hidden slots.
    bool moveTab(PanelId panel, PanelId target);
    bool setPanelTitle(PanelId panel, std::wstring title);
    // UI thread during run(). Supply both View captions when a View menu is installed.
    // Listed panels are renamed in place. Invalid captions or IDs reject the entire update.
    bool setCaptions(const WorkspaceCaptions& captions);

    // One tab group per initial native window. The first is the persistent host.
    // An empty layout opens all panels in registration order in a single window.
    // An explicit layout must contain every registered ID exactly once.
    // Runs the UI thread's message loop. Returns zero on normal close.
    int run(std::vector<std::vector<PanelId>> windows = {});
    int run(std::vector<std::vector<PanelId>> windows, const WorkspaceEvents& events);

    // UI-thread actions during run(). Move an existing panel relative to another
    // panel, or open it in a floating window. Return false for invalid IDs or a no-op.
    bool dockPanel(PanelId panel, PanelId target, Placement placement);
    bool floatPanel(PanelId panel);

    // During run(). Inactive tabs count as visible. Showing a hidden panel
    // selects it at its previous position. Hiding keeps its form mounted.
    bool isPanelVisible(PanelId panel) const;
    // True when the panel belongs to a secondary host, including a hidden tab.
    bool isPanelFloating(PanelId panel) const;
    bool setPanelVisible(PanelId panel, bool visible);
    // Select an existing visible tab without closing, reordering or remounting it.
    // Preserve leaves focus outside the group alone. Restore requests the last
    // usable control in the panel. Hidden and unknown IDs return false.
    bool activatePanel(PanelId panel, FocusPolicy focus = FocusPolicy::preserve);
    // Restore the window groups passed to run(), including their default bounds.
    bool resetLayout();
    // Request application-wide exit from any panel on the UI thread.
    bool requestClose();
    // Register before run. A matching workspace shortcut takes precedence in all its panels.
    bool setCommands(std::vector<WorkspaceCommand> commands);

    // UI thread only. A mounted form keeps its view and controls across docking.
    // Returns nullptr outside run(), for unknown IDs and for painted surfaces.
    ui::FormView* form(PanelId id) const;
    void repaint();
    // UI thread during run(). Schedule an active, visible Surface only. Rectangles
    // are panel-local logical pixels, excluding the tab strip. Empty requests fail.
    bool repaint(PanelId panel);
    bool repaint(PanelId panel, SurfaceRect rect);
    bool repaint(PanelId panel, int x, int y, int width, int height) {
        return repaint(panel,{x,y,width,height});
    }

private:
    std::unique_ptr<detail::Session> session_;
};

} // namespace xn::dock
