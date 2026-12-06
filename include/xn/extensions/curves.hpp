#pragma once

#include "xn/surface.hpp"
#include <array>

namespace xn::curves {
struct Point { double x, y; };
enum class Preset { linear, easeIn, easeOut, easeInOut };

// Cubic easing from (0,0) to (1,1). X is normalized time; handles support vertical overshoot.
class Cubic {
public:
    const std::array<Point,2>& handles() const { return handles_; }
    bool setHandle(int index, Point value); // x in [0,1], y in [-0.5,1.5].
    Point point(double parameter) const;
    double valueAt(double x) const;
    static Cubic preset(Preset preset);
private:
    std::array<Point,2> handles_{{{0.42,0},{0.58,1}}};
};

class Editor {
public:
    explicit Editor(Cubic value = {}) : value_(value) {}
    const Cubic& value() const { return value_; }
    void setValue(Cubic value); // Silent. Replaces an active preview.
    std::function<void(const Cubic& before,const Cubic& after)> onEdit;
    dock::Surface surface();
private:
    Cubic value_, preview_;
    bool dragging_=false;
    int selected_=0;
    int downX_=0, downY_=0;
    void commit(Cubic next);
    bool input(const dock::SurfaceInput& event);
    void paint(dock::Canvas&,int,int,const ui::Palette&);
};
}
