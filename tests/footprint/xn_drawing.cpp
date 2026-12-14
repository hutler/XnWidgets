#include "xn/extensions/drawing.hpp"
namespace {
struct Null : xn::dock::Canvas {
    void fill(int,int,int,int,xn::ui::Color) override {}
    void text(int,int,int,int,std::wstring_view,xn::ui::Color) override {}
} canvas;
int probe=(xn::drawing::Painter(canvas,1,1).ellipse({0,0},1,1,0),1);
}
