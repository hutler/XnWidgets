#pragma once

#include "xn/surface.hpp"

namespace xn::range {
struct Interval { double first=0, last=1; };
// Displays a viewport inside a normalized domain. Drag an edge to zoom or the middle to pan.
class Slider {
public:
    static constexpr double minimumSpan=.01;
    Interval value() const { return value_; }
    Interval displayed() const { return drag_==Drag::none ? value_ : preview_; }
    bool setValue(Interval range); // Silent. Rejects invalid values without changing the current gesture.
    std::function<void(Interval before,Interval after)> onEdit;
    void paint(dock::Canvas&,int width,int height,const ui::Palette&) const;
    bool input(const dock::SurfaceInput&);
    dock::Surface surface();
private:
    enum class Drag { none, first, last, pan };
    Drag drag_=Drag::none;
    Interval value_,preview_;
    int down_=0;
    void commit(Interval next);
};
}
