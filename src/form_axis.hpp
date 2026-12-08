#pragma once
#include <algorithm>

namespace xn::ui::detail {
// Allocate spare pixels in declaration order. The last growing child gets the remainder.
struct FormAxis {
    int extra, growing;
    int take(int natural, bool grow, int remaining) {
        if (grow) {
            const int share = extra / growing--;
            natural += share;
            extra -= share;
        }
        return std::min(natural, std::max(0, remaining));
    }
};
}
