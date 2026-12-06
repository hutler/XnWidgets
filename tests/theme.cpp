#include "xn/theme.hpp"
#include <cstdio>

using namespace xn::ui;

int main() {
    ControlStyle buttons, swatch;
    buttons.normal.background = 0x294058;
    buttons.normal.text = 0xffffff;
    buttons.hover.background = 0x3e6081;
    swatch.normal.background = 0x14283c;
    swatch.hover.background = 0x4777aa;
    swatch.focused.border = 0xffcc00;
    swatch.disabled.text = 0x999999;
    swatch.cornerRadius = 9;
    auto paint = [&](ControlState state) {
        return controlPaint(darkPalette, Type::button, &buttons, &swatch, state);
    };
    auto normal = paint({});
    if (normal.background != *swatch.normal.background || normal.text != *buttons.normal.text ||
        normal.cornerRadius != 9) return 1;
    ControlState state;
    state.hover = state.focused = true;
    auto focused = paint(state);
    if (focused.background != *swatch.hover.background || focused.border != *swatch.focused.border) return 1;
    state.disabled = true;
    auto disabled = paint(state);
    if (disabled.text != *swatch.disabled.text || disabled.background != darkPalette.background) return 1;

    ControlStyle checkbox;
    checkbox.checked.accent = 0x884466;
    state = {};
    state.checked = true;
    auto checked = controlPaint(lightPalette, Type::checkBox, &checkbox, nullptr, state);
    if (checked.accent != *checkbox.checked.accent || checked.text != lightPalette.text) return 1;
    state.hover = state.pressed = true;
    auto active = controlPaint(darkPalette, Type::toggleButton, nullptr, nullptr, state);
    if (active.background != darkPalette.accent || active.text != darkPalette.onAccent) return 1;
    ControlStyle toggleStyle;
    toggleStyle.checked.background = 0x346159;
    if (controlPaint(lightPalette, Type::toggleButton, nullptr, &toggleStyle, state).background !=
        *toggleStyle.checked.background) return 1;
    state.hover = state.pressed = false;
    auto selection = controlPaint(darkPalette, Type::comboBox, nullptr, nullptr, state);
    if (selection.background != darkPalette.selection || selection.text != darkPalette.onSelection) return 1;
    ControlStyle listStyle;
    listStyle.checked.background = 0x364865;
    selection = controlPaint(darkPalette, Type::comboBox, nullptr, &listStyle, state);
    if (selection.background != *listStyle.checked.background) return 1;
    std::puts("Palette, type and instance overrides compose across interaction states.");
}
