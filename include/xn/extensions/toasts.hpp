#pragma once
#include "xn/surface.hpp"
#include <chrono>
#include <deque>

namespace xn {
class Toasts {
public:
    using Clock=std::chrono::steady_clock;
    struct Notice {
        std::wstring message, action;
        std::function<void()> invoke;
        std::chrono::milliseconds duration{4000};
    };
    void show(Notice notice,Clock::time_point now=Clock::now());
    bool tick(bool visible,Clock::time_point now=Clock::now());
    void clear() { entries_.clear(); }
    size_t size() const { return entries_.size(); }
    // Overlay in the bottom right corner of an existing surface. No new window or focus request.
    void paint(dock::Canvas&,int width,int height,const ui::Palette&) const;
    bool input(const dock::SurfaceInput&);
private:
    struct Entry { Notice notice; Clock::time_point expires; };
    std::deque<Entry> entries_;
};
} // namespace xn
