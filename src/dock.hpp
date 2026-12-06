#pragma once

#include "xn/split.hpp"
#include "split_layout.hpp"
#include <memory>
#include <vector>

namespace xn {

using PanelId = int;

struct Point {
    int x, y;
};

struct Rect {
    int x, y, w, h;
    bool contains(Point p) const;
};

enum class Zone { tabs, left, right, top, bottom };
using Axis = ui::Axis;

// A leaf owns tab IDs. A branch divides its rectangle between two children.
struct Node {
    std::vector<PanelId> tabs;
    PanelId active = 0;
    Axis axis = Axis::horizontal;
    double ratio = 0.5;
    std::unique_ptr<Node> first, second;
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
Rect preview(Rect bounds, Zone zone);
bool movePanel(Node& sourceRoot, Node& source, PanelId panel, Node& target, Zone zone);

} // namespace xn
