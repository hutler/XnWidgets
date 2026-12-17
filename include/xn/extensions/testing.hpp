#pragma once
#include "xn/dock.hpp"
#include "xn/table_result.hpp"

namespace xn::testing {
struct Metrics {
    int width=640,height=480,dpi=96,characterWidth=8,lineHeight=14;
    // Optional monochrome glyph, sampled at logical pixel coordinates.
    std::function<bool(char32_t,int,int)> ink;
};
struct Rect { int x,y,width,height; };
class RasterCanvas final : public dock::Canvas {
public:
    explicit RasterCanvas(Metrics metrics={});
    const ui::IconRaster& image() const { return image_; }
    double pixelScale() const override { return metrics_.dpi/96.; }
    using Canvas::overlay;
    bool overlay(int,int,int,int,const ui::IconRaster&) override;
    bool blit(int,int,int,int,const ui::IconRaster&) override;
    void fill(int,int,int,int,ui::Color) override;
    void text(int,int,int,int,std::wstring_view,ui::Color) override;
private:
    Metrics metrics_;
    ui::IconRaster image_;
    bool draw(int,int,int,int,const ui::IconRaster*,ui::Color,bool);
};

class Session {
public:
    explicit Session(ui::Form form,Metrics metrics={});
    ~Session();
    ui::FormView& view();
    void resize(Metrics);
    std::optional<Rect> bounds(ui::Id) const;
    bool clipped(ui::Id) const;
    ui::Id focus() const;
    bool tab(bool backwards=false);
    bool edit(ui::Id,const std::wstring&);
    bool click(ui::Id);
    // Route a key to the focused control. Use WorkspaceSession::send for shortcuts.
    bool send(dock::KeyboardEvent);
    // User actions on a mounted tree with TreeOptions. Selection notifies once on change.
    bool selectTree(ui::Id tree,const std::vector<ui::Id>& ids);
    bool beginTreeRename(ui::Id tree,ui::Id node);
    bool submitTreeRename(ui::Id tree,std::wstring name);
    bool cancelTreeRename(ui::Id tree);
    // Start from a selected node. A drop returns true only when onDrop ran.
    bool beginTreeDrag(ui::Id tree,ui::Id source);
    bool dropTree(ui::Id tree,ui::Id target);
    bool cancelTreeDrag(ui::Id tree);
    // Mounted table_tools binding. Inclusive, zero-based display coordinates.
    bool selectTableRange(ui::Id table,ui::TableRange range);
    std::optional<ui::TableRange> tableRange(ui::Id table) const;
    std::optional<std::wstring> copyTableTsv(ui::Id table) const;
    // nullopt = unavailable. A rejected attempt has a result with an absolute cell error.
    std::optional<table_tools::Result> pasteTableTsv(ui::Id table,std::wstring_view text);
    bool beginCell(ui::Id table,ui::Id row,int column);
    bool submitCell(ui::Id table,std::wstring value,int tabDirection=0);
    void cancelCell(ui::Id table);
    struct Draft { ui::Id row; int column; std::wstring value,error; };
    std::optional<Draft> draft(ui::Id control) const; // Table cell or tree name.
    bool closed() const;
    ui::IconRaster snapshot() const;
private:
    friend class WorkspaceSession;
    bool clickAt(int x,int y);
    struct Host;
    std::unique_ptr<Host> host_;
};
class SurfaceSession {
public:
    explicit SurfaceSession(dock::Surface surface);
    ~SurfaceSession();
    bool focus(bool);
    bool send(dock::KeyboardEvent);
    bool send(const dock::SurfaceInput&);
private:
    friend class WorkspaceSession;
    bool captured() const;
    struct State;
    std::unique_ptr<State> state_;
};

// A synchronous test host. Uses the portable docking tree and the native XnDock
// file format. There are no OS windows, event loop or GPU viewport callbacks.
class WorkspaceSession {
public:
    using PanelId=dock::PanelId;
    explicit WorkspaceSession(Metrics window={});
    ~WorkspaceSession();

    // Register forms and painted surfaces before open(). An empty list of
    // windows opens one group in registration order, as in dock::Workspace.
    bool addPanel(dock::Panel);
    bool setCommands(std::vector<dock::WorkspaceCommand>,
                     std::function<bool(ui::Shortcut)> onShortcut={});
    bool open(std::vector<std::vector<PanelId>> windows={});

    // Window 1 persists when emptied. Other window IDs are local to a layout.
    int windowCount() const;
    int windowOf(PanelId) const; // 0 for an unknown or unmounted panel.
    bool isPanelFloating(PanelId) const;
    bool isPanelVisible(PanelId) const; // Includes background tabs.
    bool setPanelVisible(PanelId,bool);
    dock::TabGroup tabGroup(PanelId) const;
    bool floatPanel(PanelId);
    // A zero target with Placement::tabs returns a panel to an empty main window.
    bool dockPanel(PanelId panel,PanelId target,dock::Placement);
    bool resetLayout();

    // Logical body bounds in the owning window, only for active tabs.
    std::optional<Rect> bounds(PanelId) const;
    Session* form(PanelId) const; // Stays mounted across moves and layout restores.
    bool activatePanel(PanelId, dock::FocusPolicy focus = dock::FocusPolicy::preserve);
    bool focusPanel(PanelId);    // Select a visible tab. Zero clears focus.
    PanelId focusedPanel() const;
    bool send(int window,dock::SurfaceInput); // Window-local pointer input.
    bool send(dock::KeyboardEvent);           // Shortcuts first, then the focused panel.

    // After open(). A failed restore leaves the layout and focus intact.
    std::string saveLayout() const;
    bool restoreLayout(const std::string& bytes);
    bool saveLayoutFile(const std::filesystem::path&) const;
    bool restoreLayoutFile(const std::filesystem::path&);
private:
    struct State;
    std::unique_ptr<State> state_;
};
}
