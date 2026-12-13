#pragma once

#include "xn/theme.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace xn::ui { struct Icon; struct IconRaster; }
namespace xn::dock {

// Coordinates and sizes are in logical pixels relative to the panel body.
class Canvas {
public:
    virtual ~Canvas() = default;
    virtual double pixelScale() const { return 1; }
    // Opaque ARGB pixels, scaled into logical bounds. False requests the portable fallback.
    virtual bool blit(int,int,int,int,const ui::IconRaster&) { return false; }
    virtual void fill(int x, int y, int width, int height, ui::Color color) = 0;
    virtual void text(int x, int y, int width, int height, std::wstring_view value, ui::Color color) = 0;
    virtual void line(int x, int y, int endX, int endY, ui::Color color) {
        const double dx = double(endX) - x, dy = double(endY) - y;
        const double steps = (std::max)(std::abs(dx), std::abs(dy));
        if (!steps) { fill(x, y, 1, 1, color); return; }
        for (double i = 0; i <= steps; ++i)
            fill(int(std::lround(x + dx * (i / steps))), int(std::lround(y + dy * (i / steps))), 1, 1, color);
    }
};

enum class InputKind { down, doubleClick, move, up, wheel, key, cancel };
enum class MouseButton { none, primary, middle, secondary };
enum class Key {
    none, escape, insert, erase, left, right, up, down, home, end, enter, space, tab, backspace,
    a = 'A', b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u, v, w, x, y, z
};

struct SurfaceInput {
    InputKind kind;
    int x = 0, y = 0, width = 0, height = 0;
    MouseButton button = MouseButton::none;
    Key key = Key::none;
    double wheel = 0; // Wheel notches, positive for zoom in.
    bool ctrl = false, shift = false;
};

struct SurfaceAction {
    std::wstring title;
    std::function<void()> invoke;
    std::shared_ptr<const ui::Icon> icon;
};

struct Surface {
    std::function<void(Canvas&, int width, int height, const ui::Palette&)> paint;
    std::function<void(int x, int y, int width, int height)> onPress;
    // Returning true consumes the event and requests a repaint. A handled button
    // press captures the pointer until release or cancel, including outside the panel.
    std::function<bool(const SurfaceInput&)> onInput;
    std::function<std::vector<SurfaceAction>(int x, int y)> contextMenu;
};

} // namespace xn::dock
