#pragma once
#include "xn/history.hpp"
namespace xn::controls {
template<class Read,class Write,class T>
bool transact(History& history,Read read,Write write,const T& before,const T& after) {
    if (read()!=before) return false;
    if (before==after) return true;
    if (!write(after)) return false;
    history.record([=]{return read()==after && write(before);},
                   [=]{return read()==before && write(after);});
    return true;
}
}
