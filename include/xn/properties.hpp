#pragma once

#include "xn/ui.hpp"
#include <variant>

namespace xn::ui {

// Reads target the current object. A failed write must leave the document unchanged.
// Validation returns an empty string on success or an application-supplied diagnostic.
template<class T> struct PropertyBinding {
    std::function<T()> read;
    std::function<bool(const T&)> write;
    std::function<std::wstring(const T&)> validate;
};

using PropertyValue = std::variant<std::wstring,bool,double>;
struct PropertyCategory {
    Id id;
    std::wstring title;
    std::vector<Id> fields;
    bool expanded = true;
};

struct BoundProperty {
    PropertyRow row;
    std::variant<PropertyBinding<std::wstring>,PropertyBinding<bool>,PropertyBinding<double>> binding;
};
BoundProperty textProperty(Id id, std::wstring label, PropertyBinding<std::wstring> binding, int maxLength = 256);
BoundProperty flagProperty(Id id, std::wstring label, PropertyBinding<bool> binding, std::wstring caption = {});
BoundProperty numberProperty(Id id, std::wstring label, PropertyBinding<double> binding, NumberRange range);

// A choice stores one exact string from the list. An unknown value displays no selection.
BoundProperty choiceProperty(Id id, std::wstring label, PropertyBinding<std::wstring> binding,
                             std::vector<std::wstring> options);

class PropertySet {
public:
    explicit PropertySet(std::vector<BoundProperty> fields);
    Widget grid(int labelWidth = 120, int gap = 6) const;
    // Each field belongs to exactly one section. Section IDs are also form IDs.
    Widget categories(const std::vector<PropertyCategory>& groups, int labelWidth = 120, int gap = 6) const;
    // Form adapters for group editing. Neither calls a single-object callback.
    // A null value means mixed when enabled, or an empty selection when disabled.
    bool loadValue(FormView& view, Id field, const PropertyValue* value, bool enabled = true) const;
    std::optional<PropertyValue> draft(const FormView& view, Id field, std::wstring& error) const;
    // Load on opening and selection changes. With no object, clear and disable all editors.
    void load(FormView& view, bool hasObject = true) const;
    // Empty string means success. Unknown IDs return nullopt. On rejection the draft stays visible.
    std::optional<std::wstring> edit(FormView& view, Id field) const;
    // Validate a single-line draft before touching the editor. Unknown/non-text IDs return nullopt.
    // On success, optionally refresh just this mounted field without firing onChange.
    std::optional<std::wstring> editText(Id field, const std::wstring& draft, FormView* view = nullptr) const;
private:
    std::vector<BoundProperty> fields_;
};
}
