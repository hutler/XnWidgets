#include "xn/extensions/gradient.hpp"

namespace { volatile auto sample = xn::gradient::Ramp{}.sample(0.25).rgb; }
