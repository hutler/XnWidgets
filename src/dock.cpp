#include "dock.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace xn {

PanelId Node::firstVisibleTab() const {
    for (PanelId id : tabs) if (!hidden.count(id)) return id;
    return 0;
}

bool Node::hasVisiblePanels() const {
    return first ? first->hasVisiblePanels() || second->hasVisiblePanels() : visibleTabs() != 0;
}

void Node::setTabVisible(PanelId panel,bool visible) {
    if (visible) { hidden.erase(panel); active=panel; return; }
    hidden.insert(panel);
    if (active!=panel) return;
    active=0;
    bool past=false;
    for (auto id:tabs) {
        if (id==panel) past=true;
        if (hidden.count(id)) continue;
        active=id; // Last visible predecessor, or the first visible successor.
        if (past) break;
    }
}

Node* Node::findPanel(PanelId panel) {
    if (!first) return std::find(tabs.begin(), tabs.end(), panel) != tabs.end() ? this : nullptr;
    if (Node* group = first->findPanel(panel)) return group;
    return second->findPanel(panel);
}

bool Rect::contains(Point p) const {
    return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h;
}

static void divide(Rect bounds, Axis axis, ui::SplitRange range, double ratio, Rect& first, Rect& second) {
    first = second = bounds;
    if (axis == Axis::horizontal) {
        first.w = range.first(ratio);
        second.x += first.w + range.handle;
        second.w = range.available - first.w;
    } else {
        first.h = range.first(ratio);
        second.y += first.h + range.handle;
        second.h = range.available - first.h;
    }
}

static int minimum(const Node& node, Axis axis, const Node* vacated) {
    if (&node == vacated) return 0;
    if (!node.first) return node.visibleTabs() ? (axis == Axis::horizontal ? 80 : 56) : 0;
    const int a = minimum(*node.first, axis, vacated), b = minimum(*node.second, axis, vacated);
    if (!a || !b) return a + b;
    return node.axis == axis ? a + ui::splitterThickness + b : std::max(a, b);
}

static void collect(Node& node, Rect bounds, const Node* vacated, std::vector<Area>& areas,
                    std::vector<DockDivider>* dividers) {
    if (!node.first) {
        areas.push_back({&node, bounds});
        return;
    }
    const int aMin = minimum(*node.first, node.axis, vacated), bMin = minimum(*node.second, node.axis, vacated);
    if (!aMin || !bMin) {
        Node& remaining = bMin ? *node.second : *node.first;
        collect(remaining, bounds, vacated, areas, dividers);
        return;
    }
    Rect a, b;
    const auto range = ui::splitRange(node.axis == Axis::horizontal ? bounds.w : bounds.h, ui::splitterThickness,
        aMin, bMin);
    if (dividers) dividers->push_back({&node, bounds, range});
    divide(bounds, node.axis, range, node.ratio, a, b);
    collect(*node.first, a, vacated, areas, dividers);
    collect(*node.second, b, vacated, areas, dividers);
}

std::vector<Area> layout(Node& root, Rect bounds, const Node* vacated, std::vector<DockDivider>* dividers) {
    std::vector<Area> areas;
    if (dividers) dividers->clear();
    collect(root, bounds, vacated, areas, dividers);
    return areas;
}

Zone dropZone(Rect r, Point p) {
    // At a corner, prefer the nearest edge. Keep a generous central tab target.
    const int left = p.x - r.x, right = r.x + r.w - 1 - p.x;
    const int top = p.y - r.y, bottom = r.y + r.h - 1 - p.y;
    const int side = std::min(left, right), end = std::min(top, bottom);
    const bool nearSide = side < r.w / 4, nearEnd = end < r.h / 4;
    if (nearSide && (!nearEnd || side <= end)) return left <= right ? Zone::left : Zone::right;
    if (nearEnd) return top <= bottom ? Zone::top : Zone::bottom;
    return Zone::tabs;
}

Rect preview(Rect r, Zone zone) {
    if (zone == Zone::tabs) return r;
    Rect a, b;
    const bool horizontal = zone == Zone::left || zone == Zone::right;
    const auto range = ui::splitRange(horizontal ? r.w : r.h, ui::splitterThickness, 0, 0);
    divide(r, horizontal ? Axis::horizontal : Axis::vertical, range, 0.5, a, b);
    return zone == Zone::left || zone == Zone::top ? a : b;
}

DockGuides dockGuides(Rect body, bool allowTabs, bool allowSides, double scale) {
    const auto px = [scale](int units) { return std::max(1, int(std::lround(units * scale))); };
    const int gap = px(4);
    const int extent = std::min(body.w, body.h);
    const int side = std::min(px(36), (extent - 2 * gap) / 3);
    const bool cross = allowSides && side >= px(16);
    const int size = cross ? side : std::clamp(extent, 0, px(36));
    const int x = body.x + (body.w - size) / 2, y = body.y + (body.h - size) / 2;
    auto tile = [&](int dx, int dy, bool visible) -> Rect {
        return visible ? Rect{x + dx * (size + gap), y + dy * (size + gap), size, size} : Rect{};
    };
    return {{{Zone::tabs, tile(0, 0, allowTabs && size >= px(16))},
             {Zone::left, tile(-1, 0, cross)}, {Zone::right, tile(1, 0, cross)},
             {Zone::top, tile(0, -1, cross)}, {Zone::bottom, tile(0, 1, cross)}}};
}

static void collapseEmpty(Node& node) {
    if (!node.first) return;
    collapseEmpty(*node.first);
    collapseEmpty(*node.second);
    const bool firstEmpty = !node.first->first && node.first->tabs.empty();
    const bool secondEmpty = !node.second->first && node.second->tabs.empty();
    if (firstEmpty || secondEmpty) {
        auto survivor = std::move(firstEmpty ? node.second : node.first);
        node = std::move(*survivor);
    }
}

bool movePanel(Node& sourceRoot, Node& source, PanelId panel, Node& target, Zone zone) {
    auto it = std::find(source.tabs.begin(), source.tabs.end(), panel);
    if (it == source.tabs.end() || source.hidden.count(panel) || target.first) return false;
    if (&source == &target && (zone == Zone::tabs || source.visibleTabs() == 1)) return false;

    if (!target.visibleTabs()) zone = Zone::tabs;
    std::unique_ptr<Node> existing, incoming;
    if (zone == Zone::tabs) {
        target.tabs.push_back(panel);
        target.active = panel;
    } else {
        existing = std::make_unique<Node>();
        incoming = std::make_unique<Node>();
        incoming->tabs.push_back(panel);
        incoming->active = panel;
    }
    source.tabs.erase(it);
    if (source.active == panel) source.active = source.firstVisibleTab();

    if (zone != Zone::tabs) {
        *existing = std::move(target);
        const bool insertFirst = zone == Zone::left || zone == Zone::top;
        target = Node{};
        target.axis = zone == Zone::left || zone == Zone::right ? Axis::horizontal : Axis::vertical;
        target.first = insertFirst ? std::move(incoming) : std::move(existing);
        target.second = insertFirst ? std::move(existing) : std::move(incoming);
    }
    collapseEmpty(sourceRoot);
    return true;
}

Rect previewDrop(const Node& destinationRoot, Rect bounds, const Node& source, PanelId panel,
                 const Node& target, Zone zone) {
    // Run the same transfer on a copy: removing a source leaf can expand the
    // target, and adding a split can change the minimum size of its ancestors.
    Node copy, external;
    external.tabs = {panel};
    Node* from = &external;
    Node* to = nullptr;
    auto clone = [&](auto& recurse, const Node& original, Node& node) -> void {
        node.tabs = original.tabs;
        node.hidden = original.hidden;
        node.active = original.active;
        node.ratio = original.ratio;
        node.axis = original.axis;
        if (&original == &source) from = &node;
        if (&original == &target) to = &node;
        if (original.first) {
            node.first = std::make_unique<Node>();
            node.second = std::make_unique<Node>();
            recurse(recurse, *original.first, *node.first);
            recurse(recurse, *original.second, *node.second);
        }
    };
    clone(clone, destinationRoot, copy);
    if (to && movePanel(from == &external ? external : copy, *from, panel, *to, zone)) {
        for (const Area& a : layout(copy, bounds))
            if (a.group->active == panel) return a.bounds;
    }
    return {};
}

} // namespace xn
