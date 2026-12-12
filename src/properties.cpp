#include "xn/properties.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace xn::ui {
BoundProperty textProperty(Id id, std::wstring label, PropertyBinding<std::wstring> binding, int maxLength) {
    return {{std::move(label),textField(id,L"",maxLength)},std::move(binding)};
}
BoundProperty flagProperty(Id id, std::wstring label, PropertyBinding<bool> binding, std::wstring caption) {
    return {{std::move(label),checkBox(id,std::move(caption),false)},std::move(binding)};
}
BoundProperty numberProperty(Id id, std::wstring label, PropertyBinding<double> binding, NumberRange range) {
    if (!std::isfinite(range.minimum) || !std::isfinite(range.maximum) || range.minimum > range.maximum ||
        !std::isfinite(range.step) || range.step <= 0) throw std::invalid_argument("Invalid property range");
    auto editor = numberField(id,range.minimum,range);
    return {{std::move(label),std::move(editor)},std::move(binding)};
}
PropertySet::PropertySet(std::vector<BoundProperty> fields) : fields_(std::move(fields)) {
    std::vector<Id> ids;
    for (const auto& field : fields_) {
        const auto id = field.row.editor.id;
        if (id <= 0 || !std::visit([](const auto& b){ return b.read && b.write; },field.binding) ||
            std::find(ids.begin(),ids.end(),id) != ids.end())
            throw std::invalid_argument("Each property needs a unique positive ID, a reader and a writer");
        ids.push_back(id);
    }
}
Widget PropertySet::grid(int labelWidth, int gap) const {
    std::vector<PropertyRow> rows;
    for (const auto& field : fields_) rows.push_back(field.row);
    return propertyGrid(std::move(rows),labelWidth,gap);
}
void PropertySet::load(FormView& view, bool hasObject) const {
    for (const auto& field : fields_) {
        const Id id = field.row.editor.id;
        view.setEnabled(id,hasObject);
        if (auto* flag = std::get_if<PropertyBinding<bool>>(&field.binding))
            view.setChecked(id,hasObject && flag->read());
        else if (auto* text = std::get_if<PropertyBinding<std::wstring>>(&field.binding))
            view.setTextSilently(id,hasObject ? text->read() : L"");
        else
            view.setTextSilently(id,hasObject ? formatNumber(std::get<PropertyBinding<double>>(field.binding).read()) : L"");
    }
}
template<class T>
static std::wstring commit(const PropertyBinding<T>& binding, const T& value) {
    if (binding.validate) {
        auto error = binding.validate(value);
        if (!error.empty()) return error;
    }
    if (value == binding.read() || binding.write(value)) return {};
    return L"Could not apply this value.";
}
std::optional<std::wstring> PropertySet::editText(Id id, const std::wstring& draft, FormView* view) const {
    for (const auto& field : fields_) {
        if (field.row.editor.id != id) continue;
        const auto* text = std::get_if<PropertyBinding<std::wstring>>(&field.binding);
        if (!text) break;
        if (draft.size() > static_cast<std::size_t>(field.row.editor.maxLength) ||
            draft.find_first_of(L"\r\n\0",0,3) != draft.npos)
            return L"Invalid single-line text.";
        auto error = commit(*text,draft);
        if (error.empty() && view) view->setTextSilently(id,text->read());
        return error;
    }
    return {};
}
std::optional<std::wstring> PropertySet::edit(FormView& view, Id id) const {
    for (const auto& field : fields_) {
        if (field.row.editor.id != id) continue;
        if (auto* text = std::get_if<PropertyBinding<std::wstring>>(&field.binding))
            return commit(*text,view.text(id));
        if (auto* flag = std::get_if<PropertyBinding<bool>>(&field.binding)) {
            if (view.checkState(id)==CheckState::mixed) return L"Choose a value.";
            return commit(*flag,view.checked(id));
        }
        const auto value = view.number(id);
        if (!value) return L"Enter a number.";
        const auto range = field.row.editor.numberRange.value();
        if (*value < range.minimum || *value > range.maximum)
            return L"Enter a value between " + formatNumber(range.minimum) + L" and " + formatNumber(range.maximum) + L".";
        return commit(std::get<PropertyBinding<double>>(field.binding),*value);
    }
    return {};
}
}
