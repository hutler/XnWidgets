#pragma once

#include "xn/icon.hpp"
#include "xn/files.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xn::dock {

// Coordinates and sizes are in logical pixels relative to the panel body.
struct SurfaceRect { int x, y, width, height; };

class Canvas {
public:
    virtual ~Canvas() = default;
    virtual double pixelScale() const { return 1; }
    // Conservative logical bounds of this paint pass. No value means draw the full canvas.
    virtual std::optional<SurfaceRect> dirtyRect() const { return {}; }
    // Opaque ARGB pixels, scaled into logical bounds. False requests the portable fallback.
    virtual bool blit(int,int,int,int,const ui::IconRaster&) { return false; }
    // Source-over, straight alpha. Old canvas implementations may decline it.
    virtual bool overlay(int,int,int,int,const ui::IconRaster&) { return false; }
    bool overlay(int x,int y,int w,int h,const ui::Icon& icon) {
        const auto side=(std::max)(w,h)*pixelScale();
        if (w<=0 || h<=0 || !(side>0 && side<=2147483647.)) return false;
        const auto* raster=icon.rasterFor((std::max)(1,int(std::lround(side))));
        return raster && overlay(x,y,w,h,*raster);
    }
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
    pageUp, pageDown, shift, control, alt, meta,
    digit0='0', digit1,digit2,digit3,digit4,digit5,digit6,digit7,digit8,digit9,
    a = 'A', b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u, v, w, x, y, z,
    f1=112,f2,f3,f4,f5,f6,f7,f8,f9,f10,f11,f12,
    leftBracket,rightBracket,minus,equal,keypadAdd,keypadSubtract
};

enum class KeyboardKind { press, repeat, release, cancel, text, focusIn, focusOut };
struct KeyboardEvent {
    KeyboardKind kind;
    Key key = Key::none;
    unsigned physical = 0; // Platform scan code / hardware keycode, scoped to this device.
    bool ctrl=false, shift=false, alt=false, meta=false;
    std::wstring text; // Committed text only, independent of physical keys.
    // US physical position for [ ] - = keypad +/- and Space. None if unknown.
    // key is the backend's logical binding, physical is a device-specific code.
    Key position=Key::none;
};

struct SurfaceInput {
    InputKind kind;
    int x = 0, y = 0, width = 0, height = 0;
    MouseButton button = MouseButton::none;
    Key key = Key::none;
    double wheel = 0; // Wheel notches, positive for zoom in.
    bool ctrl = false, shift = false;
    bool spaceDown = false; // Snapshot at down/doubleClick, even before focus moves here.
};

struct SurfaceAction {
    std::wstring title;
    std::function<void()> invoke;
    std::shared_ptr<const ui::Icon> icon;
};

struct Surface {
    std::function<void(Canvas&, int width, int height, const ui::Palette&)> paint;
    std::function<void(int x, int y, int width, int height)> onPress;
    // Returning true consumes the event and repaints this surface. A targeted repaint
    // during the callback restricts the update to the requested region. A handled button
    // press captures the pointer until release or cancel, including outside the panel.
    std::function<bool(const SurfaceInput&)> onInput;
    std::function<std::vector<SurfaceAction>(int x, int y)> contextMenu;
    // Return true to suppress the legacy key event and request repaint.
    std::function<bool(const KeyboardEvent&)> onKeyboard;
    FileHandler onFiles;
};

} // namespace xn::dock
