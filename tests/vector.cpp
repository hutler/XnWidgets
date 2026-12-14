#include "xn/extensions/vector.hpp"
#include "xn/extensions/testing.hpp"
#include <limits>
#include <cstdio>
#define CHECK(x) do { if (!(x)) {std::fprintf(stderr,"check failed at %d: %s\n",__LINE__,#x);return 1;} } while(false)
using namespace xn::vg;
int main() {
    Shape s;
    s.path.roundedRect({0,0,20,20},5).ellipse({10,10},4,4);
    s.fill=Paint::solid(0x20ddaa);
    CHECK(hitTest(s,{10,10}) && hitTest(s,{5,0}) && !hitTest(s,{0,0}));
    s.rule=FillRule::evenOdd;
    CHECK(!hitTest(s,{10,10}) && hitTest(s,{10,2}));
    auto img=rasterize({s},20,20);
    CHECK(img.valid() && img.pixels[210]==0 && img.pixels[10]==0xff20ddaa);
    CHECK(std::any_of(img.pixels.begin(),img.pixels.end(),[](auto p){return (p>>24)>0 && (p>>24)<255;}));
    Options o;
    s.transform=Transform::translate(20,0)*Transform::rotate(1.57079632679);
    o.view=Transform::scale(2,1);
    o.clip=Rect{0,0,20,20};
    CHECK(hitTest(s,{4,10},o) && !hitTest(s,{36,10},o));
    img=rasterize({s},40,20,o);
    CHECK(img.pixels[404]==0xff20ddaa && !img.pixels[436]);
    for (int dpi:{96,120,144,192}) {
        xn::testing::RasterCanvas canvas({40,20,dpi});
        CHECK(paint(canvas,{s},40,20,o));
        auto& image=canvas.image();
        CHECK(image.width==40*dpi/96);
        CHECK(image.pixels[image.width*(10*dpi/96)+4*dpi/96]==0xff20ddaa);
        CHECK(hitTest(s,{4,10},o,dpi/96.));
    }
    s={};
    s.path.moveTo({5,5}).lineTo({15,5}).lineTo({15,15});
    s.fill={};
    s.stroke=Paint::solid(0xffffff,128);
    s.width=4;
    CHECK(hitTest(s,{3,5}) && !hitTest(s,{2.99,5}) && !hitTest(s,{16.8,3.2}));
    s.cap=Cap::butt;
    s.join=Join::miter;
    CHECK(!hitTest(s,{4,5}) && hitTest(s,{16.8,3.2}));
    img=rasterize({s},20,20);
    CHECK(img.pixels[114]==0x80ffffff && img.pixels[14]==0);
    s.transform=Transform::scale(2,.5);
    CHECK(hitTest(s,{32,5}) && !hitTest(s,{35,5}));
    s={};
    s.path.roundedRect({0,0,9,9});
    s.fill=Paint::linear({.5,0},{8.5,0},{{0,{0xff0000}},{1,{0x0000ff}}});
    img=rasterize({s},9,9);
    CHECK(img.pixels[0]==0xffff0000 && img.pixels[4]==0xff800080 && img.pixels[8]==0xff0000ff);
    // A vertical gradient is constant along a scanline only until the object rotates.
    s.fill=Paint::linear({0,.5},{0,8.5},{{0,{0xff0000}},{1,{0x0000ff}}});
    auto vertical=rasterize({s},9,9);
    CHECK(vertical.pixels[0]==vertical.pixels[8] && vertical.pixels[36]==0xff800080);
    s.transform={0,1,-1,0,9,0};
    auto rotated=rasterize({s},9,9);
    CHECK(rotated.pixels[0]==0xff0000ff && rotated.pixels[8]==0xffff0000);
    s.transform={};
    s.fill=Paint::radial({4.5,4.5},4,{{0,{0xffffff}},{1,{0,0}}});
    img=rasterize({s},9,9);
    CHECK(img.pixels[40]==0xffffffff && img.pixels[42]==0x80ffffff && !img.pixels[44]);
    Shape red;
    red.path.roundedRect({0,0,9,9});
    red.fill=Paint::solid(0xff0000);
    CHECK(rasterize({red,s},9,9).pixels[42]==0xffff8080);
    s={};
    s.path.moveTo({0,10}).quadraticTo({10,-10},{20,10}).cubicTo({20,20},{0,20},{0,10}).close();
    CHECK(hitTest(s,{10,1}) && !hitTest(s,{1,1}));
    s.path={};
    s.path.arc({10,10},8,8,0,-3.14159265359).close();
    CHECK(hitTest(s,{10,6}) && !hitTest(s,{10,14}));
    s.path={};
    s.path.moveTo({1,1}).lineTo({1,1}).close().ellipse({0,0},0,1);
    CHECK(!hitTest(s,{1,1}) && rasterize({s},2,2).valid());
    s.path.moveTo({0,0}).lineTo({std::numeric_limits<double>::quiet_NaN(),0});
    CHECK(!rasterize({s},10,10).valid() && !hitTest(s,{1,1}));
    CHECK(!rasterize({},100000,100000).valid() && !Transform::scale(0,1).inverse());
}
