#pragma once

#include "xn/split.hpp"
#include "xn/dock_placement.hpp"
#include "split_layout.hpp"
#include <array>
#include <memory>
#include <set>
#include <vector>

namespace xn {

using PanelId = int;

struct Point {
    int x, y;
};

struct Rect {
    int x, y, w, h;
    bool contains(Point p) const {
        return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h;
    }
};

using Zone = dock::Placement;
struct DockGuide { Zone zone; Rect bounds; };
using DockGuides = std::array<DockGuide, 5>;
using Axis = ui::Axis;

// A leaf owns tab IDs. A branch divides its rectangle between two children.
struct Node {
    std::vector<PanelId> tabs;
    PanelId active = 0;
    Axis axis = Axis::horizontal;
    double ratio = 0.5;
    std::unique_ptr<Node> first, second;
    // Hidden tabs keep their positions in tabs and in the split tree.
    std::set<PanelId> hidden;
    std::size_t visibleTabs() const { return tabs.size() - hidden.size(); }
    PanelId firstVisibleTab() const;
    void setTabVisible(PanelId panel, bool visible);
    Node* findPanel(PanelId panel);
    bool hasVisiblePanels() const;
};

struct Area {
    Node* group;
    Rect bounds;
};

struct DockDivider {
    Node* branch;
    Rect bounds;
    ui::SplitRange range;
};

// For drag previews, vacated is the leaf that will lose its last tab.
std::vector<Area> layout(Node& root, Rect bounds, const Node* vacated = nullptr,
                         std::vector<DockDivider>* dividers = nullptr);
Zone dropZone(Rect bounds, Point cursor);
DockGuides dockGuides(Rect body, bool allowTabs, bool allowSides, double scale = 1);
Rect preview(Rect bounds, Zone zone);
Rect previewDrop(const Node& destinationRoot, Rect bounds, const Node& source, PanelId panel,
                 const Node& target, Zone zone);
bool movePanel(Node& sourceRoot, Node& source, PanelId panel, Node& target, Zone zone);

} // namespace xn
