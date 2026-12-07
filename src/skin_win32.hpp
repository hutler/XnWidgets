#pragma once
#include "xn/skin_artwork.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>

namespace xn::ui::win32 {
// Coordinates and edgeScale use the caller's DC mapping (device or workspace logical units).
inline bool drawAtlas(HDC dc, RECT r, const SkinAtlas* a, int row, double edgeScale) {
    if (!a || !a->valid() || r.right <= r.left || r.bottom <= r.top) return false;
    const int edge=std::max(1L,std::lround(a->border*edgeScale));
    const int dx=std::min<int>(edge,(r.right-r.left)/2), dy=std::min<int>(edge,(r.bottom-r.top)/2);
    const LONG x[]={r.left,r.left+dx,r.right-dx,r.right};
    const LONG y[]={r.top,r.top+dy,r.bottom-dy,r.bottom};
    const int s[]={0,a->border,a->tile-a->border,a->tile};
    BITMAPINFO info{};
    info.bmiHeader={sizeof(BITMAPINFOHEADER),a->tile,-a->tile,1,32,BI_RGB};
    const auto* pixels=a->pixels.data()+row*a->tile*a->tile;
    const int previous=SetStretchBltMode(dc,COLORONCOLOR);
    for (int j=0;j<3;++j) for (int i=0;i<3;++i) {
        if (x[i+1]==x[i] || y[j+1]==y[j]) continue;
        // GDI addresses source rectangles from the bottom even for a top-down DIB.
        StretchDIBits(dc,x[i],y[j],x[i+1]-x[i],y[j+1]-y[j],s[i],a->tile-s[j+1],
                      s[i+1]-s[i],s[j+1]-s[j],pixels,&info,DIB_RGB_COLORS,SRCCOPY);
    }
    SetStretchBltMode(dc,previous);
    return true;
}
}
