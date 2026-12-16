#include "catalog.hpp"
#include <cmath>
#include <map>

namespace showcase {
// Small diagrams in a 48-unit square, rasterized once per entry at startup.
static std::shared_ptr<const ui::Icon> draw(Page page) {
    auto icon=std::make_shared<ui::Icon>();
    constexpr int n=96;
    icon->width=icon->height=n;
    icon->pixels.resize(n*n);
    using ui::Color;
    constexpr Color mint=0x5bddbf,blue=0x7dbaff,amber=0xffbc70,pink=0xf58aa6,
                    lilac=0xc095ff,ink=0x1d2634,white=0xe6edf7;
    const Color key=page%4==0 ? mint : page%4==1 ? amber : page%4==2 ? blue : lilac;
    auto stroke=[&](double x,double y,double u,double v,Color color,double width=2) {
        double a=u-x,b=v-y;
        for (int j=0;j<n;++j) for (int i=0;i<n;++i) {
            double dx=(i+.5)/2-x,dy=(j+.5)/2-y;
            double t=std::clamp((dx*a+dy*b)/std::max(.0001,a*a+b*b),0.,1.);
            const double coverage=std::clamp(width*.5+.5-std::hypot(dx-a*t,dy-b*t),0.,1.);
            if (coverage<=0) continue;
            auto& pixel=icon->pixels[j*n+i];
            auto component=[&](int bit) {
                return Color(std::lround(((color>>bit)&255)*coverage+
                    ((pixel>>bit)&255)*(1-coverage)))<<bit;
            };
            pixel=0xff000000|component(16)|component(8)|component(0);
        }
    };
    auto pill=[&](int x,int y,int w,int h,Color c) {stroke(x,y,x+w,y,c,h);};
    auto dot=[&](int x,int y,Color c,int d=6){pill(x,y,0,d,c);};
    for (int j=0;j<n;++j) for (int i=0;i<n;++i) {
        double d=std::hypot(std::max(0.,std::abs(i-47.5)-27),std::max(0.,std::abs(j-47.5)-24));
        icon->pixels[j*n+i]=(Color(255*std::clamp((18-d)/2.,0.,1.))<<24)|ink;
    }
    switch (page) {
    case controls:
        for (int y:{14,24,34}) pill(10,y,28,2,white);
        dot(19,14,mint,8);dot(32,24,blue,8);dot(15,34,amber,8);break;
    case lab:
        pill(16,11,16,3,white);stroke(19,11,19,21,white);stroke(29,11,29,21,white);
        stroke(19,21,10,36,white);stroke(29,21,38,36,white);pill(10,36,28,2,white);
        for (int i=0;i<8;++i) pill(18-i/2,26+i,12+2*(i/2),2,mint);
        dot(23,21,blue,3);dot(26,16,mint,2);break;
    case image:
        dot(32,15,amber,7);stroke(8,33,19,19,mint,3);stroke(19,19,34,36,mint,3);
        stroke(27,28,33,23,blue,3);stroke(33,23,40,32,blue,3);break;
    case tiles:case layout:
        for (int j:{16,31}) for (int i:{15,32}) pill(i,j,2,11,i==15?(j==16?mint:amber):(j==16?blue:lilac));
        if (page==layout) pill(15,16,19,11,blue);
        break;
    case graph:
        stroke(12,13,35,24,white);stroke(12,35,35,24,white);
        dot(12,13,blue,9);dot(12,35,mint,9);dot(35,24,lilac,11);break;
    case timeline:
        pill(12,15,14,6,blue);pill(20,24,16,6,mint);pill(14,33,16,6,lilac);
        stroke(23,9,23,39,amber);pill(21,9,4,4,amber);break;
    case vectors:
        stroke(10,31,20,13,mint,2);stroke(20,13,36,26,mint,2);
        stroke(36,26,10,31,mint,2);
        dot(10,31,white,7);dot(20,13,amber,7);dot(36,26,white,7);break;
    case curve:
        stroke(9,35,21,35,white,1);stroke(27,13,39,13,white,1);
        for (int i=0;i<=30;++i) {
            double t=i/30.;
            stroke(i+9,35-22*t*t*(3-2*t),i+9,35-22*t*t*(3-2*t),mint,3);
        }
        dot(9,35,white);dot(39,13,white);break;
    case gizmo:
        stroke(24,25,24,10,mint,3);stroke(24,25,39,33,pink,3);stroke(24,25,9,33,blue,3);
        dot(24,10,mint);dot(39,33,pink);dot(9,33,blue);dot(24,25,white);break;
    case colors:case cobalt:
        for (int i=0;i<6;++i) {
            constexpr Color palette[]={0x5aeacd,0x65bafa,0x5b81f0,0x9871ed,0xe68bba,0xffaf7b};
            stroke(11+5*i,17,11+5*i,page==colors?31:20+i*3,palette[i],5);
        }
        break;
    case rangeBar:
        pill(9,24,30,3,white);pill(15,24,16,5,mint);
        for (int x:{15,31}) stroke(x,16,x,32,mint,5);
        break;
    case counter:
        stroke(24,12,24,36,mint,5);pill(12,24,24,5,mint);break;
    case split:
        for (int i:{13,35}) stroke(i,14,i,34,blue,7);
        stroke(24,10,24,38,mint);dot(24,24,white);break;
    case docking:case platform:
        pill(10,11,28,3,white);stroke(15,19,15,34,key,9);
        pill(27,21,8,7,blue);
        pill(27,32,8,7,amber);break;
    case properties:
        dot(24,15,blue,11);pill(18,30,12,10,mint);break;
    case documents:
        pill(6,11,15,7,blue);pill(23,11,10,7,mint);dot(17,14,pink,4);
        pill(6,19,36,19,key);pill(11,24,24,3,white);pill(11,30,15,3,white);break;
    case menus:
        dot(11,14,mint);pill(19,14,18,3,white);pill(12,24,25,5,blue);
        pill(12,34,15,3,white);break;
    case repaintDemo:
        pill(5,9,18,30,key);pill(25,9,18,30,key);
        pill(8,15,12,7,mint);pill(28,25,12,7,blue);break;
    case inputLab:case tools:
        for(int i:{12,24,36}) {dot(i,16,i==12?mint:i==24?blue:pink,8);pill(i-3,26,6,2,white);}
        pill(9,33,21,2,key);break;
    default:
        for (int j:{13,23,33}) {
            if (page==collections) dot(12,j,key,5);
            int x=page==collections?20:11;
            pill(x,j,(j==33?29:37)-x,3,j==13?key:white);
        }
        break;
    }
    return icon;
}

std::shared_ptr<const ui::Icon> illustration(Page page) {
    // Both tile views request thumbnails on the UI thread, including during resize.
    static std::map<Page,std::shared_ptr<const ui::Icon>> cache;
    auto& icon=cache[page];
    if (!icon) icon=draw(page);
    return icon;
}
} // namespace showcase
