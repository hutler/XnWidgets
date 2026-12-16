#pragma once
#include "xn/dock.hpp"
#include <algorithm>
#include <memory>

namespace demo {
// The marker carries the paint counter, so moving it only damages a small area.
inline xn::dock::Surface repaintSurface(xn::dock::Workspace& app,int id,xn::ui::Color accent) {
    using namespace xn::dock;
    struct Marker {
        SurfaceRect bounds{20,78,136,52};
        unsigned paints=0;
    };
    auto marker=std::make_shared<Marker>();
    Surface surface;
    surface.onInput=[marker,&app,id](const SurfaceInput& e) {
        if (e.kind!=InputKind::move) return false;
        auto& r=marker->bounds;
        const auto old=r;
        r.x=std::clamp(e.x+14,0,std::max(0,e.width-r.width));
        r.y=std::clamp(e.y+14,0,std::max(0,e.height-r.height));
        if (r.x==old.x && r.y==old.y) return false;
        // Cover the old marker as well, including when the pointer jumps.
        app.repaint(id,{std::min(old.x,r.x),std::min(old.y,r.y),
                        r.width+std::abs(old.x-r.x),r.height+std::abs(old.y-r.y)});
        return true;
    };
    surface.paint=[marker,accent](Canvas& canvas,int w,int h,const xn::ui::Palette&) {
        ++marker->paints;
        const auto dirty=canvas.dirtyRect().value_or(SurfaceRect{0,0,w,h});
        const int right=dirty.x+dirty.width,bottom=dirty.y+dirty.height;
        canvas.fill(dirty.x,dirty.y,dirty.width,dirty.height,0x151b23);
        for (int y=dirty.y/24*24;y<bottom;y+=24)
            for (int x=dirty.x/24*24;x<right;x+=24)
                canvas.fill(x,y,2,2,0x35404d);
        if (dirty.y<60) {
            canvas.text(20,10,w-36,24,L"Проведите мышью по холсту",0xf2f5fb);
            canvas.text(20,34,w-36,24,L"Масштаб "+std::to_wstring(std::lround(canvas.pixelScale()*100))+L" %",accent);
        }
        const auto r=marker->bounds;
        if (r.x>=right || r.y>=bottom || r.x+r.width<=dirty.x || r.y+r.height<=dirty.y) return;
        canvas.fill(r.x,r.y,r.width,r.height,accent);
        canvas.fill(r.x+1,r.y+1,r.width-2,r.height-2,0x202b38);
        canvas.text(r.x+10,r.y+3,r.width-14,22,L"Кадр  "+std::to_wstring(marker->paints),accent);
        canvas.text(r.x+10,r.y+25,r.width-14,22,
            std::to_wstring(dirty.width)+L" × "+std::to_wstring(dirty.height),0xf2f5fb);
    };
    return surface;
}
} // namespace demo
