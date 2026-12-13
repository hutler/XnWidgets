#pragma once
#include "xn/surface.hpp"
#include "xn/ui.hpp"
#include "xn/history.hpp"

namespace xn {
class Scrubber {
public:
    using Read=std::function<double()>;
    using Write=std::function<bool(double)>;
    Scrubber(std::wstring label,ui::NumberRange limits,History& history,Read read,Write write);
    bool input(const dock::SurfaceInput&);
    void paint(dock::Canvas&,int width,int height,const ui::Palette&) const;
    double value() const { return active_ ? preview_ : read_(); }
    bool dragging() const { return active_; }
private:
    std::wstring label_;
    ui::NumberRange limits_;
    History& history_;
    Read read_;
    Write write_;
    double start_=0,preview_=0;
    int last_=0;
    bool active_=false;
};
} // namespace xn
