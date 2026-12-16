#include "surface_damage.hpp"
#include <climits>
#include <cstdio>
using namespace xn;
using namespace xn::dock;
using namespace xn::dock::detail;

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#test); return 1; } } while(false)

int main() {
    CHECK(!clipSurface({0,0,0,10},100,100));
    CHECK(!clipSurface({0,0,10,-1},100,100));
    CHECK(!clipSurface({INT_MIN,5,INT_MAX,4},100,100));
    CHECK(!clipSurface({INT_MAX,5,INT_MAX,4},100,100));
    const auto edge=clipSurface({-2,97,8,INT_MAX},100,100);
    CHECK(edge && edge->x==0 && edge->y==97 && edge->width==6 && edge->height==3);
    // Check every phase of both edges against exact rational pixel coordinates.
    for (int n:{4,5,6,7,8}) for (int x=0;x<8;++x) for (int y=32;y<40;++y) {
        const double scale=n/4.;
        auto px=[n](int i){return (i*n+2)/4;};
        Rect body{x,y,49,31}, pixels{px(x),px(y),px(x+49)-px(x),px(y+31)-px(y)};
        const auto all=damagePixels({},body,pixels,scale);
        CHECK(all && all->x==pixels.x && all->y==pixels.y && all->w==pixels.w && all->h==pixels.h);
        for (int i=0;i<49;++i) for (int j=0;j<31;++j) {
            const auto d=damagePixels(SurfaceRect{i,j,1,1},body,pixels,scale);
            CHECK(d && d->x==std::max(px(x),(x+i)*n/4) && d->y==std::max(px(y),(y+j)*n/4));
            CHECK(d->x+d->w==std::min(px(x+49),((x+i+1)*n+3)/4));
            CHECK(d->y+d->h==std::min(px(y+31),((y+j+1)*n+3)/4));
            auto b=paintBounds(*d,body,scale);
            CHECK(b.x>=0 && b.y>=0 && b.x<=i && b.y<=j);
            CHECK(b.x+b.width>i && b.y+b.height>j && b.x+b.width<=49 && b.y+b.height<=31);
        }
    }
}
