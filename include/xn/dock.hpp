#pragma once

#include "xn/dock_placement.hpp"
#include "xn/ui.hpp"
#include <filesystem>
#include <variant>

namespace xn::dock {

using PanelId = int;

// Coordinates are logical pixels relative to the panel body, below its tab strip.
class Canvas {
public:
    virtual ~Canvas() = default;
    virtual void fill(int x, int y, int width, int height, ui::Color color) = 0;
    virtual void text(int x, int y, int width, int height, std::wstring_view value, ui::Color color) = 0;
};

struct Surface {
    std::function<void(Canvas&, int width, int height, const ui::Palette&)> paint;
    std::function<void(int x, int y, int width, int height)> onPress;
};

struct Panel {
    PanelId id;
    std::wstring title;
    std::variant<ui::Form, Surface> content;
};

namespace detail { struct Session; }

class Workspace {
public:
    // A supplied theme provider styles the host and all its panels. It is
    // queried on creation and on system settings/theme changes.
    explicit Workspace(std::wstring title, std::function<ui::Theme()> theme = {});
    ~Workspace();
    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;

    // Register before run(). IDs must be positive and unique. Panel forms
    // support the standard widget tree and callbacks, with no top-level menu.
    // FormView::close() requests closure of the containing native window.
    bool addPanel(Panel panel);

    // Before run(), opt in to restoring and saving the layout at this path.
    // Use stable panel IDs across launches. An empty path disables persistence.
    // With persistence, closing the first host saves all windows and ends run().
    // An unusable layout falls back to the initial windows passed to run().
    // A failed save makes run() return nonzero.
    bool setLayoutFile(std::filesystem::path path);

    // Install a native menu on each host. Each listed registered panel gets a
    // checked visibility toggle; the last command restores the initial layout.
    // Call before run(). Captions are supplied by the application.
    bool setViewMenu(std::wstring title, std::vector<PanelId> panels, std::wstring resetCaption);

    // One tab group per initial native window. The first is the persistent host.
    // An empty layout opens all panels in registration order in a single window.
    // An explicit layout must contain every registered ID exactly once.
    // Runs the UI thread's message loop. Returns zero on normal close.
    int run(std::vector<std::vector<PanelId>> windows = {});

    // UI-thread actions during run(). Move an existing panel relative to another
    // panel, or open it in a floating window. Return false for invalid IDs or a no-op.
    bool dockPanel(PanelId panel, PanelId target, Placement placement);
    bool floatPanel(PanelId panel);

    // During run(). Inactive tabs count as visible. Showing a hidden panel
    // selects it at its previous position. Hiding keeps its form mounted.
    bool isPanelVisible(PanelId panel) const;
    bool setPanelVisible(PanelId panel, bool visible);
    // Restore the window groups passed to run(), including their default bounds.
    bool resetLayout();

    // UI thread only. A mounted form keeps its view and controls across docking.
    // Returns nullptr outside run(), for unknown IDs and for painted surfaces.
    ui::FormView* form(PanelId id) const;
    void repaint();

private:
    std::unique_ptr<detail::Session> session_;
};

} // namespace xn::dock
