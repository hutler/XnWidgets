#include "xn/extensions/multi_edit.hpp"

namespace {
xn::History history;
xn::multi_edit::Editor editor(history,{
    [](int id,int){ return xn::multi_edit::Value{id==1}; },
    [](int,const auto&){ return true; },{}
});
const bool selected=editor.select({1,2});
volatile auto mixed=editor.inspect(3).state();
}
