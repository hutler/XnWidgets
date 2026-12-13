#include "xn/extensions/scrubber.hpp"

namespace {
xn::History history;
xn::Scrubber number(L"Scale",{0,100,1},history,[]{return 20.;},[](double){return true;});
}
