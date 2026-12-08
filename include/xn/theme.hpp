#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>

namespace xn::ui {

using Color = std::uint32_t; // 0xRRGGBB, independent of the platform pixel format.
enum class Type { row, column, label, textField, numberField, checkBox, button, space, radioButton,
    splitter, scrollArea, comboBox, tabs, groupBox, toggleButton, slider, colorPicker, grid, flow, frame,
    section, multiline, list, tree, table, progress, toolbar, tiles };
enum class ThemeMode { system, light, dark };

struct Palette {
    Color background, surface, raised, selection, text, muted, border, accent, onAccent, onSelection;
};

inline constexpr Palette lightPalette{
    0xf3f5f6, 0xffffff, 0xe7ebee, 0xcce7e1, 0x18272a, 0x526266, 0x819194, 0x096657, 0xffffff, 0x163c35};
inline constexpr Palette darkPalette{
    0x1a1e23, 0x23282f, 0x2b3138, 0x39434c, 0xe4e9ec, 0xa6b3bb, 0x78858e, 0x5dcab1, 0x102620, 0xe4e9ec};

struct ColorOverride {
    std::optional<Color> background, text, border, accent;
};

struct ControlStyle {
    ColorOverride normal, checked, hover, pressed, focused, disabled;
    std::optional<int> cornerRadius; // Push buttons, in logical pixels.
};

struct SkinArtwork;
struct Theme {
    ThemeMode mode = ThemeMode::system;
    Palette light = lightPalette, dark = darkPalette;
    std::map<Type, ControlStyle> controls;
    std::shared_ptr<const SkinArtwork> artwork;
};

struct ControlState {
    bool checked = false, hover = false, pressed = false, focused = false, disabled = false;
};

struct ControlPaint {
    Color background, text, border, accent;
    int cornerRadius;
};

// Each state layers palette defaults, the type rule, then the instance rule.
// Simultaneous states apply in order: checked, hover, pressed, focused, disabled.
ControlPaint controlPaint(const Palette& palette, Type type, const ControlStyle* typeRule,
                          const ControlStyle* instanceRule, ControlState state);

} // namespace xn::ui
