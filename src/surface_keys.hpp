#pragma once
#include "xn/surface.hpp"
#include <map>
#include <utility>

namespace xn::dock::detail {
// One tracker per native keyboard focus owner. Releases after cancellation are ignored.
class SurfaceKeys {
    Surface* target_=nullptr;
    std::map<unsigned,KeyboardEvent> held_;
public:
    bool focus(Surface* next) {
        if (target_==next) return false;
        auto* old=std::exchange(target_,next);
        auto held=std::exchange(held_,{});
        bool dirty=false;
        if (old && old->onKeyboard) {
            for (auto& pair:held) {
                pair.second.kind=KeyboardKind::cancel;
                dirty|=old->onKeyboard(pair.second);
            }
            dirty|=old->onKeyboard({KeyboardKind::focusOut});
        }
        if (next && next->onKeyboard) dirty|=next->onKeyboard({KeyboardKind::focusIn});
        return dirty;
    }
    bool active() const { return target_ && target_->onKeyboard; }
    bool held(unsigned code) const { return held_.count(code)!=0; }
    bool send(KeyboardEvent event) {
        if (!active()) return false;
        if (event.kind==KeyboardKind::text) {
            if (event.text.empty() || event.text.front()<32 || event.text.front()==127) return false;
        } else if (event.kind==KeyboardKind::release) {
            auto it=held_.find(event.physical);
            if (it==held_.end()) return false;
            event.key=it->second.key;
            held_.erase(it);
        } else if (event.kind==KeyboardKind::press) {
            auto result=held_.emplace(event.physical,event);
            if (!result.second) {
                event.kind=KeyboardKind::repeat;
                event.key=result.first->second.key;
            }
        }
        return target_->onKeyboard(event);
    }
};
}
