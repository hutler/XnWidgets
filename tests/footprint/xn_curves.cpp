#include "xn/extensions/curves.hpp"

// Keep one real call in the link, even when the compiler optimizes the caller.
namespace { volatile double sample = xn::curves::Cubic{}.valueAt(0.25); }
