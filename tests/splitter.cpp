#include "split_layout.hpp"

#include <limits>

int main() {
    using namespace xn::ui;
    const auto normal = splitRange(310, 10, 70, 90);
    if (normal.first(0) != 70 || normal.first(1) != 210 || normal.first(0.5) != 150) return 1;
    if (normal.first(normal.moved(200, 0.5)) != 200) return 1;
    if (normal.first(normal.moved(-500, 0.5)) != 70) return 1;
    if (normal.first(normal.moved(500, 0.5)) != 210) return 1;
    if (normal.moved(210, 0.9) != 0.9) return 1; // Clicking a constrained bar must not overwrite preference.
    if (normal.first(std::numeric_limits<double>::quiet_NaN()) != 150) return 1;
    const auto tight = splitRange(110, 10, 25, 100);
    if (tight.first(0.9) != 20 || tight.moved(98, 0.9) != 0.9) return 1;
    const auto tiny = splitRange(3, 10, 50, 50);
    if (tiny.first(0.5) || tiny.handle != 3 || tiny.moved(10, 0.5) != 0.5) return 1;
    return 0;
}
