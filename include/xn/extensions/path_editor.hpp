#pragma once
#include "xn/extensions/vector.hpp"

namespace xn::paths {
enum class Tool { select, pen };
struct Node {
    size_t contour=0, index=0;
    bool operator==(Node b) const { return contour==b.contour && index==b.index; }
};

// Keep the editor alive while mounted. setScene and setShape are silent.
// During a drag, scene() exposes the preview. Commit one edit to application history on release.
class Editor {
public:
    void setScene(vg::Scene scene,size_t active=0);
    bool setShape(size_t index,vg::Shape shape);
    bool select(size_t index);
    size_t active() const { return active_; }
    const vg::Scene& scene() const { return scene_; }
    const std::vector<Node>& selected() const { return selected_; }
    void setTool(Tool tool);
    Tool tool() const { return tool_; }
    bool eraseSelected();
    bool toggleClosed();
    bool cancel();
    void setGrid(double spacing,bool snap=true);
    void setView(double zoom,vg::Point offset);
    vg::Transform view() const;
    std::function<void(size_t,const vg::Shape& before,const vg::Shape& after)> onEdit;
    std::function<void(size_t)> onSelect;
    dock::Surface surface();
private:
    enum class Drag { none, pan, nodes, pen, incoming, outgoing };
    vg::Scene scene_;
    size_t active_=0;
    std::vector<Node> selected_;
    Tool tool_=Tool::select;
    double zoom_=1, spacing_=0, pixelScale_=1;
    vg::Point offset_{};
    bool snap_=false;
    Drag drag_=Drag::none;
    Node target_{};
    vg::Point down_{}, panStart_{};
    vg::Shape before_;
    bool changed_=false;
    vg::Point snapped(vg::Point p) const;
    void finish();
    bool input(const dock::SurfaceInput&);
    void paint(dock::Canvas&,int,int,const ui::Palette&);
};
}
