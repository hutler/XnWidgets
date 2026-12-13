#include "xn/extensions/pickers.hpp"

namespace {
xn::Picker picker(xn::Picker::Mode::list,{{{1,L"Test",L""}},{}});
auto field=picker.field(1,1);
}
