#pragma once
#include "xn/ui.hpp"
#include "xn/surface.hpp"

namespace xn {
class ImageView {
public:
    bool setImage(std::shared_ptr<const ui::IconRaster> image); // nullptr releases the image
    void fit();
    void actualSize();
    void alphaOnly(bool value) { alpha_=value; }
    bool alphaOnly() const { return alpha_; }
    bool dragging() const { return drag_; }
    void opacity(double value) { if (std::isfinite(value)) opacity_=std::clamp(value,0.,1.); }
    double zoom() const { return zoom_; } // device pixels per image pixel
    std::pair<double,double> imagePoint(double x,double y) const;
    bool input(const dock::SurfaceInput&);
    void paint(dock::Canvas&,int width,int height,const ui::Palette&);
private:
    std::shared_ptr<const ui::IconRaster> image_;
    double zoom_=1,device_=1,cx_=0,cy_=0,oldX_=0,oldY_=0,opacity_=1;
    int width_=0,height_=0,x_=0,y_=0;
    bool fitting_=true,alpha_=false,drag_=false;
    void constrain();
    void zoomAt(double next,double x,double y);
};
} // namespace xn
