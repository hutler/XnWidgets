#include "xn/extensions/scrubber.hpp"
#include "transaction.hpp"
#include <stdexcept>

namespace xn {
Scrubber::Scrubber(std::wstring label,ui::NumberRange limits,History& history,Read read,Write write)
    : label_(std::move(label)),limits_(limits),history_(history),read_(std::move(read)),write_(std::move(write)) {
    if (!read_ || !write_ || !std::isfinite(limits.minimum) || !std::isfinite(limits.maximum) ||
        limits.minimum>limits.maximum || !(limits.step>0) || !std::isfinite(limits.step))
        throw std::invalid_argument("Invalid scrubber binding");
}
bool Scrubber::input(const dock::SurfaceInput& e) {
    using namespace dock;
    if (e.kind==InputKind::cancel || (e.kind==InputKind::key && e.key==Key::escape)) {
        const bool was=active_; active_=false; return was;
    }
    if (e.kind==InputKind::down && e.button==MouseButton::primary && !active_) {
        start_=preview_=read_();
        last_=e.x;
        active_=std::isfinite(start_);
        return active_;
    }
    const auto step=limits_.step*(e.shift ? 0.1 : 1.);
    auto clamp=[&](double v){return std::clamp(v,limits_.minimum,limits_.maximum);};
    if (active_ && (e.kind==InputKind::move || e.kind==InputKind::up)) {
        preview_=clamp(preview_+(double(e.x)-last_)*step);
        last_=e.x;
        if (e.kind==InputKind::up) {
            active_=false;
            controls::transact(history_,read_,write_,start_,preview_);
        }
        return true;
    }
    if (!active_ && e.kind==InputKind::key && (e.key==Key::left || e.key==Key::right)) {
        auto before=read_();
        if (std::isfinite(before)) controls::transact(history_,read_,write_,before,
            clamp(before+(e.key==Key::left ? -step : step)));
        return true;
    }
    return false;
}
void Scrubber::paint(dock::Canvas& c,int w,int h,const ui::Palette& p) const {
    c.fill(0,0,w,h,active_ ? p.selection : p.raised);
    int split=w/2;
    c.text(8,0,std::max(0,split-12),h,L"\u2194  "+label_,active_ ? p.onSelection : p.text);
    c.text(split,0,std::max(0,w-split-6),h,ui::formatNumber(value()),p.accent);
}
} // namespace xn
