#include "xn/extensions/testing.hpp"
#include <stdexcept>

namespace xn::testing {
RasterCanvas::RasterCanvas(Metrics m):metrics_(std::move(m)) {
    auto pixels=[this](int n) {
        if (n<=0 || n*pixelScale()>32768 || metrics_.dpi<=0 || metrics_.characterWidth<=0 || metrics_.lineHeight<=0)
            throw std::invalid_argument("Invalid canvas metrics");
        return std::max(1,int(std::lround(n*pixelScale())));
    };
    image_.width=pixels(metrics_.width);
    image_.height=pixels(metrics_.height);
    if (size_t(image_.width)*image_.height>67108864) throw std::length_error("Canvas too large");
    image_.pixels.resize(size_t(image_.width)*image_.height,0xff000000);
}
bool RasterCanvas::draw(int x,int y,int w,int h,const ui::IconRaster* r,ui::Color color,bool alpha) {
    if (w<=0 || h<=0 || (r && !r->valid())) return false;
    auto px=[&](double n){return std::round(n*pixelScale());};
    double l=px(x),t=px(y),right=px(double(x)+w),bottom=px(double(y)+h);
    for (int j=int(std::clamp(t,0.,double(image_.height))); j<std::min(bottom,double(image_.height));++j)
        for (int i=int(std::clamp(l,0.,double(image_.width))); i<std::min(right,double(image_.width));++i) {
            auto& dst=image_.pixels[size_t(j)*image_.width+i];
            auto src=r ? r->pixels[size_t((j-t)*r->height/(bottom-t))*r->width+size_t((i-l)*r->width/(right-l))] : color;
            unsigned a=alpha ? src>>24 : 255;
            auto blend=[=](int s){return (((src>>s&255)*a+(dst>>s&255)*(255-a)+127)/255)<<s;};
            dst=0xff000000|blend(16)|blend(8)|blend(0);
        }
    return true;
}
bool RasterCanvas::overlay(int x,int y,int w,int h,const ui::IconRaster& r){return draw(x,y,w,h,&r,0,true);}
bool RasterCanvas::blit(int x,int y,int w,int h,const ui::IconRaster& r){return draw(x,y,w,h,&r,0,false);}
void RasterCanvas::fill(int x,int y,int w,int h,ui::Color c){draw(x,y,w,h,nullptr,c,false);}
void RasterCanvas::text(int x,int y,int w,int h,std::wstring_view s,ui::Color color) {
    int offset=0;
    for (size_t k=0;k<s.size() && offset<w;++k) {
        char32_t c=s[k];
        if (c>=0xd800 && c<=0xdbff && k+1<s.size() && s[k+1]>=0xdc00 && s[k+1]<=0xdfff)
            c=0x10000+((c-0xd800)<<10)+(s[++k]-0xdc00);
        for (int j=0;j<std::min(h,metrics_.lineHeight);++j)
            for (int i=0;i<std::min(w-offset,metrics_.characterWidth);++i) {
                // Default test glyphs are deterministic placeholders. Supply ink for a fixed font.
                if (metrics_.ink ? metrics_.ink(c,i,j) : (c>32 && i && j && ((c>>((i+j*3)%21))&1)))
                    fill(x+offset+i,y+j,1,1,color);
            }
        offset+=metrics_.characterWidth;
    }
}
}
