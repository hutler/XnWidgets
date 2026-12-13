#pragma once
#include "xn/surface.hpp"

namespace xn {
class StatusBar {
public:
    struct Part {
        int id;
        std::wstring text;
        int width=120, priority=0;
        int progress=-1; // 0..100 or -1 for no meter
        std::function<void()> action;
        std::optional<ui::Color> indicator;
    };
    struct Slot { int id,x,width; };
    explicit StatusBar(std::vector<Part> parts);
    bool update(int id,std::wstring text,int progress=-1);
    std::vector<Slot> layout(int width) const;
    void paint(dock::Canvas&,int width,int height,const ui::Palette&) const;
    bool input(const dock::SurfaceInput&);
private:
    std::vector<Part> parts_;
    int focus_=0;
    const Part& part(int id) const;
};
} // namespace xn
