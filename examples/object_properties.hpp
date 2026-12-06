#pragma once

#include "xn/ui.hpp"

namespace demo {
struct ObjectProperties {
    std::wstring name;
    double scale = 1;
    bool visible = true;
    xn::ui::Color color;
};

namespace properties {
enum Field { general = 1001, appearance, name, scale, visible, color };
inline constexpr xn::ui::NumberRange scaleRange{0.1, 10.0, 0.1};
inline constexpr wchar_t scaleHint[] = L"Масштаб должен быть от 0,1 до 10";

inline xn::ui::Widget editors(const ObjectProperties& object, int labelWidth = 120) {
    using namespace xn::ui;
    return column({
        section(general, L"Основные", propertyGrid({
            {L"&Имя", textField(name, object.name)},
            {L"&Масштаб", numberField(scale, object.scale, scaleRange)}
        }, labelWidth)),
        section(appearance, L"Оформление", propertyGrid({
            {L"&Видимость", checkBox(visible, L"Показывать объект", object.visible)},
            {L"&Цвет", colorPicker(color, L"Выбрать", object.color)}
        }, labelWidth))
    }, 10);
}

inline void load(xn::ui::FormView& view, const ObjectProperties& object) {
    view.setText(name, object.name);
    view.setText(scale, xn::ui::formatNumber(object.scale));
    view.setChecked(visible, object.visible);
    view.setColorValue(color, object.color);
}

enum class Edit { unchanged, applied, invalidScale };
inline Edit edit(ObjectProperties& object, xn::ui::FormView& view, xn::ui::Id id) {
    switch (id) {
    case name: object.name = view.text(id); break;
    case visible: object.visible = view.checked(id); break;
    case color: object.color = view.colorValue(id).value_or(object.color); break;
    case scale: {
        const auto value = view.number(id);
        if (!value || *value < scaleRange.minimum || *value > scaleRange.maximum) return Edit::invalidScale;
        object.scale = *value;
        break;
    }
    default: return Edit::unchanged;
    }
    return Edit::applied;
}
}
}
