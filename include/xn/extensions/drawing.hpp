#pragma once
#include "xn/surface.hpp"
namespace xn::drawing {
struct Point { double x,y; };
enum class Join { bevel,round,miter };
enum class Cap { butt,round,square };
struct Stroke {
    ui::Color color;
    double width=1;
    std::vector<double> dashes;
    Join join=Join::round;
    Cap cap=Cap::butt;
};
class Painter {
public:
    Painter(dock::Canvas& canvas,int width,int height):canvas_(canvas),width_(width),height_(height){}
    void polygon(const std::vector<Point>& points,ui::Color fill);
    void polyline(const std::vector<Point>& points,const Stroke&,bool closed=false);
    void ellipse(Point center,double rx,double ry,ui::Color fill);
    void ellipse(Point center,double rx,double ry,const Stroke&);
private:
    dock::Canvas& canvas_;
    int width_,height_;
};
}
