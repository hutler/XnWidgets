#pragma once
#include "xn/surface.hpp"
#include <map>
#include <utility>

namespace xn::dock::detail {
// Workspace shortcuts use Latin letters. Text always comes from the input method.
inline wchar_t shortcutLetter(wchar_t key) {
    constexpr std::wstring_view russian=L"\u0419\u0426\u0423\u041a\u0415\u041d\u0413\u0428\u0429\u0417"
        L"\u0424\u042b\u0412\u0410\u041f\u0420\u041e\u041b\u0414"
        L"\u042f\u0427\u0421\u041c\u0418\u0422\u042c";
    constexpr std::wstring_view latin=L"QWERTYUIOPASDFGHJKLZXCVBNM";
    auto i=russian.find(key);
    return i==russian.npos ? key : latin[i];
}

// One tracker per native keyboard focus owner. Releases after cancellation are ignored.
class SurfaceKeys {
    Surface* target_=nullptr;
    std::map<unsigned,KeyboardEvent> held_;
    bool inheritedSpace_=false;
public:
    bool focus(Surface* next) {
        if (target_==next) return false;
        auto* old=std::exchange(target_,next);
        inheritedSpace_=false;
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
    // A field may have received the press. Deliver the matching release to
    // the surface that started a gesture without synthesizing a press.
    void pointerDown(bool spaceDown) { inheritedSpace_=spaceDown; }
    bool send(KeyboardEvent event) {
        if (!active()) return false;
        if (event.kind==KeyboardKind::text) {
            if (event.text.empty() || event.text.front()<32 || event.text.front()==127) return false;
        } else if (event.kind==KeyboardKind::release) {
            auto it=held_.find(event.physical);
            if (it==held_.end()) {
                if (event.key!=Key::space || !inheritedSpace_) return false;
            } else {
                event.key=it->second.key;
                event.position=it->second.position;
                held_.erase(it);
            }
            if (event.key==Key::space) inheritedSpace_=false;
        } else if (event.kind==KeyboardKind::press) {
            auto result=held_.emplace(event.physical,event);
            if (!result.second) {
                event.kind=KeyboardKind::repeat;
                event.key=result.first->second.key;
                event.position=result.first->second.position;
            }
        }
        return target_->onKeyboard(event);
    }
};
}
