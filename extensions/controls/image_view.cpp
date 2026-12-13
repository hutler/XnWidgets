#include "xn/extensions/image_view.hpp"
namespace xn {
bool ImageView::setImage(std::shared_ptr<const ui::IconRaster> image) {
    if (image && !image->valid()) return false;
    image_=std::move(image);
    fit();
    return true;
}
void ImageView::fit() {
    fitting_=true; drag_=false;
    constrain();
}
void ImageView::actualSize() {
    zoom_=1; fitting_=false; drag_=false;
    constrain();
}
std::pair<double,double> ImageView::imagePoint(double x,double y) const {
    return {cx_+(x-width_/2.)*device_/zoom_,cy_+(y-height_/2.)*device_/zoom_};
}
void ImageView::constrain() {
    if (!image_ || width_<=0 || height_<=0) return;
    if (fitting_) {
        zoom_=device_*std::min(double(width_)/image_->width,double(height_)/image_->height);
        cx_=image_->width/2.; cy_=image_->height/2.;
    }
    auto clamp=[&](double& center,int n,int viewport) {
        const double half=std::min(n/2.,viewport*device_/(2*zoom_));
        center=std::clamp(center,half,n-half);
    };
    clamp(cx_,image_->width,width_); clamp(cy_,image_->height,height_);
}
void ImageView::zoomAt(double next,double x,double y) {
    auto before=imagePoint(x,y);
    zoom_=std::clamp(next,1./65536,256.);
    fitting_=false; drag_=false;
    auto after=imagePoint(x,y);
    cx_+=before.first-after.first; cy_+=before.second-after.second;
    constrain();
}
bool ImageView::input(const dock::SurfaceInput& e) {
    using namespace dock;
    if (!image_) return false;
    if (e.kind==InputKind::cancel || (e.kind==InputKind::key && e.key==Key::escape)) {
        if (!drag_) return false;
        cx_=oldX_; cy_=oldY_; drag_=false; constrain(); return true;
    }
    if (e.width<=0 || e.height<=0) return false;
    width_=e.width; height_=e.height;
    constrain();
    if (e.kind==InputKind::wheel && e.wheel && std::isfinite(e.wheel)) {
        zoomAt(zoom_*std::pow(1.25,std::clamp(e.wheel,-40.,40.)),e.x,e.y); return true;
    }
    if (e.kind==InputKind::doubleClick) { actualSize(); return true; }
    if (e.kind==InputKind::down && (e.button==MouseButton::primary || e.button==MouseButton::middle)) {
        drag_=true; x_=e.x; y_=e.y; oldX_=cx_; oldY_=cy_; return true;
    }
    if (drag_ && (e.kind==InputKind::move || e.kind==InputKind::up)) {
        cx_=oldX_-(double(e.x)-x_)*device_/zoom_; cy_=oldY_-(double(e.y)-y_)*device_/zoom_;
        constrain();
        if (e.kind==InputKind::up) drag_=false;
        return true;
    }
    if (e.kind!=InputKind::key) return false;
    switch (e.key) {
        case Key::f: fit(); break;
        case Key::a: alpha_=!alpha_; break;
        case Key::home: actualSize(); break;
        case Key::i: case Key::o: zoomAt(zoom_*(e.key==Key::i ? 1.25 : .8),width_/2.,height_/2.); break;
        case Key::left: cx_-=20*device_/zoom_; break;
        case Key::right: cx_+=20*device_/zoom_; break;
        case Key::up: cy_-=20*device_/zoom_; break;
        case Key::down: cy_+=20*device_/zoom_; break;
        default: return false;
    }
    constrain();
    return true;
}
void ImageView::paint(dock::Canvas& c,int w,int h,const ui::Palette& p) {
    if (!image_ || w<=0 || h<=0) return;
    device_=std::clamp(c.pixelScale(),.25,10.);
    width_=w; height_=h; constrain();
    // Bound temporary memory even for very large windows. Sample only visible pixels.
    const double scale=device_/zoom_;
    const int block=std::max(1,int(1024/device_));
    ui::IconRaster r;
    for (int by=0;by<h;by+=block) for (int bx=0;bx<w;bx+=block) {
        const int dw=std::min(block,w-bx),dh=std::min(block,h-by);
        r.width=std::max(1,int(std::lround(dw*device_)));
        r.height=std::max(1,int(std::lround(dh*device_)));
        r.pixels.resize(size_t(r.width)*r.height);
        for (int y=0;y<r.height;++y) {
            double sy=cy_+(by+(y+.5)*dh/r.height-h/2.)*scale;
            for (int x=0;x<r.width;++x) {
                double sx=cx_+(bx+(x+.5)*dw/r.width-w/2.)*scale;
                auto& dest=r.pixels[size_t(y)*r.width+x];
                dest=0xff000000|p.background;
                if (sx<0 || sy<0 || sx>=image_->width || sy>=image_->height) continue;
                auto src=image_->pixels[size_t(sy)*image_->width+size_t(sx)];
                unsigned a=unsigned((src>>24)*opacity_+.5);
                if (alpha_) {dest=0xff000000|a*0x010101;continue;}
                if (a==255) {dest=src;continue;}
                auto bg=(((bx+int(x/device_))/10+(by+int(y/device_))/10)&1) ? p.border : p.surface;
                auto channel=[&](int bit){return (((src>>bit&255)*a+(bg>>bit&255)*(255-a)+127)/255)<<bit;};
                dest=0xff000000|channel(16)|channel(8)|channel(0);
            }
        }
        if (!c.blit(bx,by,dw,dh,r)) {
            for (int y=0;y<dh;++y) for (int x=0;x<dw;++x)
                c.fill(bx+x,by+y,1,1,r.pixels[(size_t(y)*r.height/dh)*r.width+size_t(x)*r.width/dw]&0xffffff);
        }
    }
}
} // namespace xn
