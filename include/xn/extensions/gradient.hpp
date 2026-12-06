#pragma once

#include "xn/surface.hpp"

namespace xn::gradient {
struct Color { ui::Color rgb; double alpha=1; };
struct Stop { unsigned id; double position; Color color; };
class Ramp {
public:
    const std::vector<Stop>& stops() const { return stops_; }
    unsigned add(double position,Color color); // Zero on rejection.
    bool move(unsigned id,double position);
    bool setColor(unsigned id,Color color);
    bool erase(unsigned id);
    Color sample(double position) const;
private:
    std::vector<Stop> stops_{{1,0,{0x204487}},{2,1,{0xf6af48}}};
    unsigned next_=3;
};
class Editor {
public:
    const Ramp& value() const { return value_; }
    void setValue(Ramp value);
    std::function<void(const Ramp&,const Ramp&)> onEdit;
    dock::Surface surface();
private:
    Ramp value_,preview_;
    unsigned selected_=1;
    int drag_=-1; // 0 moves a stop, 1..4 edit R/G/B/A.
    int downX_=0;
    double start_=0;
    bool changed_=false;
    void paint(dock::Canvas&,int,int,const ui::Palette&);
    bool input(const dock::SurfaceInput&);
    void commit(Ramp value);
};
}
