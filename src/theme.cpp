#include "xn/theme.hpp"

#include <algorithm>

namespace xn::ui {

ControlPaint controlPaint(const Palette& p, Type type, const ControlStyle* typeRule,
                          const ControlStyle* instanceRule, ControlState state) {
    const bool field = type == Type::textField || type == Type::numberField || type == Type::comboBox ||
        type == Type::multiline || type == Type::list || type == Type::tree || type == Type::table || type == Type::progress;
    const bool push = type == Type::button || type == Type::toggleButton || type == Type::colorPicker || type == Type::section;
    const bool activeToggle = type == Type::toggleButton && state.checked;
    ControlPaint result{field || push ? p.surface : p.background,
                        p.text, p.border, p.accent, 4};
    auto apply = [&](const ColorOverride& layer) {
        if (layer.background) result.background = *layer.background;
        if (layer.text) result.text = *layer.text;
        if (layer.border) result.border = *layer.border;
        if (layer.accent) result.accent = *layer.accent;
    };
    auto layer = [&](ColorOverride ControlStyle::*part) {
        if (typeRule) apply(typeRule->*part);
        if (instanceRule) apply(instanceRule->*part);
    };
    for (auto rule : {typeRule, instanceRule})
        if (rule && rule->cornerRadius) result.cornerRadius = std::max(0, *rule->cornerRadius);
    layer(&ControlStyle::normal);
    if (state.checked) {
        if (activeToggle) {
            result.background = result.border = result.accent;
            result.text = p.onAccent;
        }
        if (type == Type::comboBox || type == Type::tabs) { result.background = p.selection; result.text = p.onSelection; }
        layer(&ControlStyle::checked);
    }
    if (state.hover) {
        if (push && !activeToggle) result.background = p.raised;
        result.border = result.accent;
        layer(&ControlStyle::hover);
    }
    if (state.pressed) {
        if (push && !activeToggle) { result.background = p.selection; result.text = p.onSelection; }
        layer(&ControlStyle::pressed);
    }
    if (state.focused) {
        result.border = result.accent;
        layer(&ControlStyle::focused);
    }
    if (state.disabled) {
        result.background = p.background;
        result.text = result.accent = p.muted;
        result.border = p.border;
        layer(&ControlStyle::disabled);
    }
    return result;
}

} // namespace xn::ui
