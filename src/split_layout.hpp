#pragma once

#include <algorithm>
#include <cmath>

namespace xn::ui {

inline constexpr int splitterThickness = 10; // Logical pixels of pointer hit target.

inline double normalizedRatio(double value) {
    return std::isfinite(value) ? std::clamp(value, 0.0, 1.0) : 0.5;
}

// All lengths use the same units. The preferred ratio survives a temporary size constraint.
struct SplitRange {
    int available, handle, lower, upper;

    int first(double ratio) const {
        return std::clamp(static_cast<int>(std::lround(available * normalizedRatio(ratio))), lower, upper);
    }

    double moved(int position, double previous) const {
        const int next = std::clamp(position, lower, upper);
        if (!available || next == first(previous)) return previous;
        return static_cast<double>(next) / available;
    }
};

inline SplitRange splitRange(int extent, int thickness, int minFirst, int minSecond) {
    extent = std::max(0, extent);
    const int handle = std::clamp(thickness, 0, extent);
    const int available = extent - handle;
    minFirst = std::max(0, minFirst);
    minSecond = std::max(0, minSecond);
    const double minimum = static_cast<double>(minFirst) + minSecond;
    if (available < minimum) {
        const int share = static_cast<int>(std::lround(available * (minFirst / std::max(1.0, minimum))));
        return {available, handle, share, share};
    }
    return {available, handle, minFirst, available - minSecond};
}

} // namespace xn::ui
