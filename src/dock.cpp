#include "dock.hpp"

#include <algorithm>
#include <utility>

namespace xn {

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
    if (!node.first) return axis == Axis::horizontal ? 80 : 56;
    if (node.first.get() == vacated) return minimum(*node.second, axis, vacated);
    if (node.second.get() == vacated) return minimum(*node.first, axis, vacated);
    const int a = minimum(*node.first, axis, vacated), b = minimum(*node.second, axis, vacated);
    return node.axis == axis ? a + ui::splitterThickness + b : std::max(a, b);
}

static void collect(Node& node, Rect bounds, const Node* vacated, std::vector<Area>& areas,
                    std::vector<DockDivider>* dividers) {
    if (!node.first) {
        areas.push_back({&node, bounds});
        return;
    }
    if (node.first.get() == vacated || node.second.get() == vacated) {
        Node& remaining = node.first.get() == vacated ? *node.second : *node.first;
        collect(remaining, bounds, vacated, areas, dividers);
        return;
    }
    Rect a, b;
    const auto range = ui::splitRange(node.axis == Axis::horizontal ? bounds.w : bounds.h, ui::splitterThickness,
        minimum(*node.first, node.axis, vacated), minimum(*node.second, node.axis, vacated));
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
    const int nearest = std::min({left, right, top, bottom});
    if (nearest == left && left < std::min(68, r.w / 4)) return Zone::left;
    if (nearest == right && right < std::min(68, r.w / 4)) return Zone::right;
    if (nearest == top && top < std::min(68, r.h / 4)) return Zone::top;
    if (nearest == bottom && bottom < std::min(68, r.h / 4)) return Zone::bottom;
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
    if (it == source.tabs.end() || target.first) return false;
    if (&source == &target && (zone == Zone::tabs || source.tabs.size() == 1)) return false;

    if (target.tabs.empty()) zone = Zone::tabs;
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
    if (source.active == panel) source.active = source.tabs.empty() ? 0 : source.tabs.front();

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

} // namespace xn
