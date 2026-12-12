#include "dock_layout_file.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace xn;
using namespace xn::dock::detail;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void check() {
    WindowFrame absent{"missing",192,4000,2000,{3000,-300,1500,1000},false};
    auto placed=restoredBounds(absent,"primary",96,640,480);
    require(placed.x==0 && placed.y==0 && placed.w==640 && placed.h==480,"missing display scales and clamps");
    absent.normal={40,80,900,400};
    placed=restoredBounds(absent,"primary",96,800,600);
    require(placed.x==20 && placed.y==40 && placed.w==450 && placed.h==200,"restore physical pixels at current DPI");
    // Both axes, multiple tabs in one leaf, a non-default active tab and a separate window.
    const std::string header = "XnDock 1 1\nwindow \"screen A\" 144 1920 1080 -14 30 900 600 0\n";
    const std::string tree = "split v 0.71394581234812344\nsplit h 0.25\ntabs 2 3 3 1 2\ntabs 4 1 4\ntabs 5 1 5\n";
    const std::vector<int> ids{1,2,3,4,5,6};
    auto layout = decodeLayout("XnDock 1 2\n" + header.substr(header.find('\n') + 1) + tree +
        "window \"screen B\" 96 1280 800 17 42 310 280 1\ntabs 6 1 6\n", ids);
    require(layout.size() == 2, "two windows");
    const auto& root = layout[0].root;
    require(encodeLayout({{layout[0].frame,root},{layout[1].frame,root}}).empty(),
            "duplicate panels across windows cannot overwrite a valid layout");
    xn::Node duplicate;
    duplicate.tabs={1,2,2}; duplicate.active=1;
    require(encodeLayout({{layout[0].frame,duplicate}}).empty(),"duplicate after a repeated merge");
    require(root.first && root.second && root.axis == Axis::vertical && root.ratio == 0.71394581234812344 &&
            root.first->axis == Axis::horizontal && root.first->ratio == 0.25, "nested ratios");
    require(root.first->first->tabs == std::vector<int>({3,1,2}) && root.first->first->active == 2 &&
            layout[0].frame.normal.x == -14 && layout[1].frame.maximized, "tab order, selection and geometry");
    layout[0].frame.monitor = R"(\\.\DISPLAY1)";
    auto bytes = encodeLayout({{layout[0].frame, root}, {layout[1].frame, layout[1].root}});
    auto copy = decodeLayout(bytes, ids);
    require(copy.size() == 2 && encodeLayout({{copy[0].frame, copy[0].root}, {copy[1].frame, copy[1].root}}) == bytes &&
            copy[0].frame.monitor == layout[0].frame.monitor && copy[0].root.ratio == root.ratio,
            "lossless codec round trip");
    auto changed = decodeLayout(bytes, {3,1,5,7});
    require(changed.size() == 1 && changed[0].root.first && changed[0].root.second && changed[0].root.axis == Axis::vertical &&
            changed[0].root.first->tabs == std::vector<int>({3,1,7}) && changed[0].root.first->active == 3 &&
            changed[0].root.second->active == 5, "retired panels pruned, new panel appended");
    auto floated = decodeLayout(bytes, {6});
    require(floated.size() == 2 && floated[0].root.tabs.empty() && !floated[0].root.first &&
            floated[1].root.active == 6, "empty main host retained");
    require(decodeLayout(bytes, {70,80}).empty(), "entirely obsolete layout falls back");
    for (auto invalid : {"tabs 9 1 1", "tabs 1 2 1 1", "tabs 0 -1", "tabs 1 2 1", "tabs 1 1 1 junk",
                         "split h 0.5 tabs 1 1 1 tabs 1 1 1", "split h 0.5 tabs 1 1 1", "split v 5",
                         "split x 0.5 tabs 1 1 1 tabs 2 1 2"}) {
        require(decodeLayout(header + invalid, ids).empty(), "invalid tree rejected");
    }
    require(decodeLayout("XnDock 3 1" + header.substr(header.find('\n')) + tree, ids).empty(), "unsupported version");
    const auto v2 = "XnDock 2 1" + header.substr(header.find('\n'));
    auto hidden = decodeLayout(v2 + "split h 0.32\ntabs 0 2 -1 -2\ntabs 3 2 3 -4", {1,2,3,4});
    require(hidden.size() == 1 && hidden[0].root.first->hidden.size() == 2, "retain a fully hidden split");
    auto& branch = hidden[0].root;
    std::vector<DockDivider> bars;
    auto visible = xn::layout(branch, {0,0,800,400}, nullptr, &bars);
    require(visible.size() == 1 && visible[0].group == branch.second.get() && visible[0].bounds.w == 800 &&
            bars.empty(), "visible branch expands over hidden sibling");
    require(movePanel(branch, *branch.second, 3, *branch.first, Zone::tabs) && branch.first &&
            branch.second->hidden.count(4), "moving the final visible tab retains hidden slots");
    auto saved = decodeLayout(encodeLayout({{hidden[0].frame, branch}}), {2,3,4,5});
    require(saved.size() == 1 && saved[0].root.ratio == 0.32 && saved[0].root.first->tabs == std::vector<int>({2,3,5}) &&
            saved[0].root.first->hidden.count(2) && saved[0].root.first->active == 3 && saved[0].root.second->active == 0,
            "hidden tabs survive moves, retired IDs and newly registered panels");
    for (auto invalid : {"tabs 1 1 -1", "tabs 0 2 -1 1", "tabs 0 1 2", "tabs 0 1 -2147483648"})
        require(decodeLayout(v2 + invalid, ids).empty(), "invalid hidden or active IDs");
}
}

int main() {
    try { check(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
