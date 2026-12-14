#pragma once
#include "xn/extensions/drawing.hpp"
#include <optional>

namespace xn::vg {
using drawing::Point;
using drawing::Cap;
using drawing::Join;
struct Rect { double x, y, width, height; };

// A * B applies B first. Rotation and arc angles are in radians, positive clockwise on screen.
struct Transform {
    double a=1, b=0, c=0, d=1, tx=0, ty=0;
    Point apply(Point p) const { return {a*p.x+c*p.y+tx,b*p.x+d*p.y+ty}; }
    Transform operator*(Transform rhs) const;
    std::optional<Transform> inverse() const;
    static Transform translate(double x,double y) { return {1,0,0,1,x,y}; }
    static Transform scale(double x,double y) { return {x,0,0,y,0,0}; }
    static Transform rotate(double radians);
};

// Handles are offsets from the anchor. Two zero handles describe a straight segment.
struct Anchor { Point position, in{}, out{}; };
struct Contour { std::vector<Anchor> nodes; bool closed=false; };
struct Path {
    std::vector<Contour> contours;
    Path& moveTo(Point p);
    Path& lineTo(Point p);
    Path& cubicTo(Point control1,Point control2,Point p);
    Path& quadraticTo(Point control,Point p);
    Path& close();
    // Joins an open contour to the start of the arc. Maximum sweep is one turn.
    Path& arc(Point center,double rx,double ry,double start,double sweep);
    Path& ellipse(Point center,double rx,double ry);
    Path& roundedRect(Rect rect,double radius=0);
};

struct Ink {
    ui::Color rgb=0;
    std::uint8_t alpha=255;
    bool current=false; // Use Options::currentColor.
};
struct Stop { double offset; Ink color; };
struct Paint {
    enum class Kind { none, solid, linear, radial };
    Kind kind=Kind::none;
    Ink color{};
    Point start{}, end{};
    std::vector<Stop> stops; // Nondecreasing offsets in [0,1]. End colors extend outside.
    static Paint solid(ui::Color rgb,std::uint8_t alpha=255);
    static Paint linear(Point from,Point to,std::vector<Stop> stops);
    static Paint radial(Point center,double radius,std::vector<Stop> stops);
};
enum class FillRule { nonZero, evenOdd };
struct Shape {
    Path path;
    Paint fill=Paint::solid(0), stroke;
    double width=1;
    FillRule rule=FillRule::nonZero;
    Transform transform{};
    Cap cap=Cap::round;
    Join join=Join::round;
};
using Scene=std::vector<Shape>;
struct Options {
    Transform view{};
    std::optional<Rect> clip; // Axis-aligned in destination coordinates, after view.
    ui::Color currentColor=0;
};

// Output pixels are straight alpha ARGB. An invalid raster signals invalid input or a size limit.
ui::IconRaster rasterize(const Scene&,int width,int height,const Options& options={});
bool paint(dock::Canvas&,const Scene&,int width,int height,const Options& options={});
// Tests painted geometry including boundaries, irrespective of paint opacity.
bool hitTest(const Shape&,Point destination,const Options& options={},double pixelScale=1);
}
