#pragma once
#include "workspace_layout_x11.hpp"
#include <algorithm>

namespace xn::dock::detail {
inline std::vector<unsigned long> property(Display* d, ::Window w, Atom name, Atom type) {
    Atom actual{};
    int format=0;
    unsigned long count=0, remaining=0;
    unsigned char* data=nullptr;
    std::vector<unsigned long> result;
    if (XGetWindowProperty(d,w,name,0,4096,False,type,&actual,&format,&count,&remaining,&data)==Success &&
        actual==type && format==32 && data) {
        auto* values=reinterpret_cast<unsigned long*>(data);
        result.assign(values,values+count);
    }
    if (data) XFree(data);
    return result;
}
inline Rect intersection(Rect a, Rect b) {
    const int x=std::max(a.x,b.x), y=std::max(a.y,b.y);
    return {x,y,std::max(0,std::min(a.x+a.w,b.x+b.w)-x),std::max(0,std::min(a.y+a.h,b.y+b.h)-y)};
}
}
