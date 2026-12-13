#pragma once
#include "xn/surface.hpp"
#include <cstddef>

namespace xn {
class Breadcrumbs {
public:
    struct Part { int id; std::wstring name; };
    struct Slot { int id,x,width; }; // Zero opens the overflow menu.
    std::function<void(int)> navigate;
    bool setPath(std::vector<Part> path);
    std::vector<Slot> layout(int width) const;
    void paint(dock::Canvas&,int width,int height,const ui::Palette&) const;
    bool input(const dock::SurfaceInput&);
    bool menuOpen() const { return menu_; }
private:
    std::vector<Part> path_;
    int focus_=0, first_=0, highlight_=0;
    bool menu_=false;
    void activate(int id);
};
} // namespace xn
