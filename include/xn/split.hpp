#pragma once

namespace xn::ui {

// Axis of pane placement: horizontal lays them left/right, vertical lays them top/bottom.
enum class Axis { horizontal, vertical };

struct SplitOptions {
    double ratio = 0.5; // First pane's share of the space excluding the handle.
    int minFirst = 0, minSecond = 0; // Logical pixels. Each pane also respects its content's minimum.
};

} // namespace xn::ui
