#include "dock.hpp"
#include <algorithm>

int main() {
    using namespace xn;
    for (auto body : {Rect{80, 14, 301, 179}, Rect{3, 5, 65, 60}}) {
        const auto guides = dockGuides(body, true, true);
        for (const auto& guide : guides) {
            const auto r = guide.bounds;
            if (r.w < 16 || !body.contains({r.x, r.y}) || !body.contains({r.x+r.w-1, r.y+r.h-1})) return 1;
            const Point center{r.x+r.w/2, r.y+r.h/2};
            if (std::count_if(guides.begin(), guides.end(),
                    [&](const DockGuide& g) { return g.bounds.contains(center); }) != 1) return 1;
        }
    }
    auto own = dockGuides({0, 0, 400, 200}, false, true);
    for (const auto& g : own) if ((g.bounds.w == 0) != (g.zone == Zone::tabs)) return 1;
    auto small = dockGuides({5, 6, 30, 25}, true, true);
    for (const auto& g : small) if ((g.bounds.w > 0) != (g.zone == Zone::tabs)) return 1;
    for (double scale : {1., 1.25, 1.5, 2.}) {
        const Rect body{-1280, -180, 640, 380};
        const auto guides=dockGuides(body,true,true,scale);
        for (const auto& guide:guides) {
            const auto r=guide.bounds;
            if (r.w!=int(36*scale) || !body.contains({r.x,r.y}) ||
                !r.contains({r.x+r.w-1,r.y+r.h-1}) || r.contains({r.x+r.w,r.y})) return 1;
        }
    }

    Node root;
    root.tabs = {1, 2, 3};
    root.active = 1;
    if (!movePanel(root, root, 3, root, Zone::right)) return 1;
    root.ratio = 0.3;
    const Rect bounds{0, 0, 901, 599};
    // Moving the only tab of a split into the other pane collapses the old split.
    const Rect before = previewDrop(root, bounds, *root.second, 3, *root.first, Zone::bottom);
    if (!root.second || root.second->active != 3 || root.axis != Axis::horizontal) return 1;
    if (!movePanel(root, *root.second, 3, *root.first, Zone::bottom)) return 1;
    const auto after = layout(root, bounds);
    const auto r = after.back().bounds;
    if (after.size() != 2 || after.back().group->active != 3 || before.x != r.x || before.y != r.y ||
        before.w != r.w || before.h != r.h || before.w != bounds.w) return 1;
}
