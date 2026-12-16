#pragma once

#include "dock.hpp"
#include "xn/surface.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace xn::dock::detail {

// Clip before narrowing. Caller-supplied endpoints can exceed INT_MAX.
inline std::optional<SurfaceRect> clipSurface(SurfaceRect r,int width,int height) {
    if (r.width<=0 || r.height<=0 || width<=0 || height<=0) return {};
    const auto left=std::max(0,r.x),top=std::max(0,r.y);
    const auto right=std::min<int64_t>(width,int64_t(r.x)+r.width);
    const auto bottom=std::min<int64_t>(height,int64_t(r.y)+r.height);
    if (right<=left || bottom<=top) return {};
    return SurfaceRect{left,top,int(right-left),int(bottom-top)};
}

// Scale absolute edges, including the pane's phase within a fractional pixel.
// The host supplies its actual raster bounds so rounding never dirties a neighbour.
inline std::optional<Rect> damagePixels(std::optional<SurfaceRect> request,Rect body,
                                        Rect pixels,double scale) {
    if (pixels.w<=0 || pixels.h<=0 || body.w<=0 || body.h<=0) return {};
    if (!request) return pixels;
    const auto r=clipSurface(*request,body.w,body.h);
    if (!r) return {};
    const double x=double(body.x)+r->x, y=double(body.y)+r->y;
    const int left=std::max(pixels.x,int(std::floor(x*scale)));
    const int top=std::max(pixels.y,int(std::floor(y*scale)));
    const int right=std::min(pixels.x+pixels.w,int(std::ceil((x+r->width)*scale)));
    const int bottom=std::min(pixels.y+pixels.h,int(std::ceil((y+r->height)*scale)));
    if (right<=left || bottom<=top) return {};
    return Rect{left,top,right-left,bottom-top};
}

inline SurfaceRect paintBounds(Rect pixels,Rect body,double scale) {
    const auto left=std::clamp(int(std::floor(pixels.x/scale))-body.x,0,body.w);
    const auto top=std::clamp(int(std::floor(pixels.y/scale))-body.y,0,body.h);
    const auto right=std::clamp(int(std::ceil((pixels.x+pixels.w)/scale))-body.x,left,body.w);
    const auto bottom=std::clamp(int(std::ceil((pixels.y+pixels.h)/scale))-body.y,top,body.h);
    return {left,top,right-left,bottom-top};
}
}
