#pragma once
#include "xn/files.hpp"
#include <utility>
namespace xn::detail {
struct FileHit { const FileHandler* handler=nullptr; int x=0,y=0; };
using FileHitTest=std::function<FileHit(int,int)>;
class FileDrag {
    const FileHandler* target_=nullptr;
    FileHandler callback_;
    bool entered_=false,accepted_=false;
    FileEvent event_{FilePhase::enter,0,0};
public:
    bool accepted() const { return accepted_; }
    void leave() {
        auto cb=std::exchange(callback_,{});
        target_=nullptr;entered_=accepted_=false;
        if (cb) {event_.phase=FilePhase::leave;cb(event_);}
    }
    bool move(FileHit hit,const std::vector<std::string>& formats) {
        if (target_!=hit.handler) {
            leave();
            if (!hit.handler || !*hit.handler) return false;
            target_=hit.handler;callback_=*target_;
            event_={FilePhase::enter,hit.x,hit.y,formats};
            entered_=accepted_=callback_(event_);
        } else if (entered_) {
            event_.phase=FilePhase::move;event_.x=hit.x;event_.y=hit.y;
            accepted_=callback_(event_);
        }
        return accepted_;
    }
    template<class Read> bool drop(Read read) {
        if (!accepted_) {leave();return false;}
        auto paths=read();
        if (paths.empty()) {leave();return false;}
        auto cb=std::exchange(callback_,{});
        target_=nullptr;entered_=accepted_=false;
        auto event=std::move(event_);event.phase=FilePhase::drop;event.paths=std::move(paths);
        return cb(event);
    }
};
}
