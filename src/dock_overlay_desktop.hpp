#pragma once

#include "dock.hpp"
#include "xn/surface.hpp"
#include <algorithm>
#include <optional>

namespace xn::dock::detail {
// Four frame edges and five guide tiles. Only these rectangles cover the live panel.
struct OverlayPart {
    Rect bounds{};
    std::optional<Zone> tile;
    bool selected = false;
    bool operator==(const OverlayPart& b) const {
        return bounds.x==b.bounds.x && bounds.y==b.bounds.y && bounds.w==b.bounds.w &&
               bounds.h==b.bounds.h && tile==b.tile && selected==b.selected;
    }
};
using DockOverlay = std::array<OverlayPart, 9>;
inline constexpr const char* overlayNames[] = {
    "XnDockFrameTop","XnDockFrameBottom","XnDockFrameLeft","XnDockFrameRight",
    "XnDockTabs","XnDockLeft","XnDockRight","XnDockTop","XnDockBottom"
};
inline DockOverlay dockOverlay(const DockGuides& guides, std::optional<Zone> selected, Rect r, int edge) {
    DockOverlay parts{};
    const int h=std::min(edge,r.h), w=std::min(edge,r.w);
    parts[0].bounds={r.x,r.y,r.w,h};
    parts[1].bounds={r.x,r.y+r.h-h,r.w,h};
    parts[2].bounds={r.x,r.y,w,r.h};
    parts[3].bounds={r.x+r.w-w,r.y,w,r.h};
    for (size_t i=0;i<guides.size();++i)
        parts[4+i]={guides[i].bounds,guides[i].zone,selected==guides[i].zone};
    return parts;
}
inline void paintOverlayPart(Canvas& canvas, const OverlayPart& part, const ui::Palette& palette) {
    const int w=part.bounds.w,h=part.bounds.h;
    if (!part.tile) { canvas.fill(0,0,w,h,palette.accent); return; }
    // The miniature pane shows which side will contain the incoming panel.
    const int border=std::max(1,w/18), pad=std::max(2,w/5);
    const auto ink=part.selected ? palette.onAccent : palette.text;
    const auto face=part.selected ? palette.accent : palette.raised;
    canvas.fill(0,0,w,h,part.selected ? ink : palette.border);
    canvas.fill(border,border,w-2*border,h-2*border,face);
    canvas.fill(pad,pad,w-2*pad,h-2*pad,ink);
    Rect inner{pad+border,pad+border,w-2*(pad+border),h-2*(pad+border)};
    switch (*part.tile) {
    case Zone::tabs: inner.y+=border*2; inner.h-=border*2; break;
    case Zone::left:   inner.x+=inner.w/2; inner.w-=inner.w/2; break;
    case Zone::right:  inner.w-=inner.w/2; break;
    case Zone::top:    inner.y+=inner.h/2; inner.h-=inner.h/2; break;
    case Zone::bottom: inner.h-=inner.h/2; break;
    }
    canvas.fill(inner.x,inner.y,inner.w,inner.h,face);
}
}
