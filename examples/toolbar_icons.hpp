#pragma once
#include "xn/ui.hpp"
#include <algorithm>
#include <cmath>

namespace demo {
enum class ToolIcon { add, reset, edit, material, texture, trash, tiles };

inline std::shared_ptr<const xn::ui::Icon> toolIcon(ToolIcon tool) {
    using namespace xn::ui;
    auto icon = std::make_shared<Icon>();
    for (int side : {16, 24, 32, 48}) {
        IconRaster& raster = side == 16 ? static_cast<IconRaster&>(*icon) : icon->variants.emplace_back();
        raster.width = raster.height = side;
        raster.pixels.resize(size_t(side) * side);
        const Color ink = tool == ToolIcon::add ? 0x369c8a : tool == ToolIcon::reset ? 0xd89534 :
            tool == ToolIcon::trash ? 0xe16e72 : tool == ToolIcon::material ? 0xb48de9 :
            tool == ToolIcon::tiles ? 0xe7ae54 : 0x548fd1;
        auto stroke = [&](double x1, double y1, double x2, double y2) {
            const double dx = x2-x1, dy = y2-y1;
            for (int y = 0; y < side; ++y) for (int x = 0; x < side; ++x) {
                const double u = (x+0.5)*16/side-x1, v = (y+0.5)*16/side-y1;
                const double t = std::clamp((u*dx+v*dy)/(dx*dx+dy*dy), 0.0, 1.0);
                const double coverage = std::clamp((1.05 - std::hypot(u-t*dx, v-t*dy))*side/16+0.5, 0.0, 1.0);
                auto& pixel = raster.pixels[size_t(y)*side+x];
                const auto alpha = static_cast<Color>(std::lround(255*coverage));
                pixel = (std::max(pixel >> 24, alpha) << 24) | ink;
            }
        };
        switch (tool) {
        case ToolIcon::add:
            stroke(3,8,13,8); stroke(8,3,8,13); break;
        case ToolIcon::reset: {
            double x = 12.5, y = 10.1;
            for (int i = 0; i <= 20; ++i) {
                const double a = 0.45 - 3.9*i/20;
                const double xx = 8+5*std::cos(a), yy = 8+5*std::sin(a);
                stroke(x,y,xx,yy); x=xx; y=yy;
            }
            stroke(3.2,9.5,2,6); stroke(3.2,9.5,6.6,8); break;
        }
        case ToolIcon::edit:
            stroke(3,13,4,9.5); stroke(4,9.5,11,2.5); stroke(11,2.5,13.5,5);
            stroke(13.5,5,6.5,12); stroke(6.5,12,3,13); stroke(9.5,4,12,6.5); break;
        case ToolIcon::material:
            stroke(2,5,8,2); stroke(8,2,14,5); stroke(14,5,8,8); stroke(8,8,2,5);
            for (double y : {8.,11.}) { stroke(2,y,8,y+3); stroke(8,y+3,14,y); }
            break;
        case ToolIcon::texture:
            stroke(2,3,14,3); stroke(14,3,14,13); stroke(14,13,2,13); stroke(2,13,2,3);
            stroke(2,11,6,7); stroke(6,7,12,13); stroke(10,6,10.5,6); break;
        case ToolIcon::trash:
            stroke(2,4,14,4); stroke(6.5,2,9.5,2); stroke(4,4,5,14); stroke(5,14,11,14);
            stroke(11,14,12,4); stroke(8,7,8,11); break;
        case ToolIcon::tiles:
            for (double x : {3.,10.}) for (double y : {3.,10.})
                for (int i=0;i<4;++i) stroke(x,y+i,x+3,y+i);
            break;
        }
    }
    return icon;
}
}
