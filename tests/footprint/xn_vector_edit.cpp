#include "xn/extensions/vector_edit.hpp"

namespace {
xn::VectorEdit edit({1,2,3},4,{0,10,1},[]{return xn::VectorEdit::Value{1,2,3};},[](const auto&){return true;});
auto fields=edit.widget();
}
