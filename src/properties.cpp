#include "xn/properties.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <type_traits>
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
BoundProperty choiceProperty(Id id, std::wstring label, PropertyBinding<std::wstring> binding,
                             std::vector<std::wstring> options) {
    if (options.empty()) throw std::invalid_argument("Provide at least one choice");
    for (auto it=options.begin(); it!=options.end(); ++it)
        if (it->empty() || std::find(options.begin(),it,*it)!=it)
            throw std::invalid_argument("Choices must be nonempty and unique");
    return {{std::move(label),comboBox(id,std::move(options),-1)},std::move(binding)};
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
Widget PropertySet::categories(const std::vector<PropertyCategory>& groups, int labelWidth, int gap) const {
    std::vector<Widget> sections;
    std::vector<Id> used;
    for (const auto& group : groups) {
        if (group.id<=0 || group.title.empty() || group.fields.empty() ||
            std::find(used.begin(),used.end(),group.id)!=used.end())
            throw std::invalid_argument("Invalid property category");
        used.push_back(group.id);
        std::vector<PropertyRow> rows;
        for (auto id : group.fields) {
            auto field=std::find_if(fields_.begin(),fields_.end(),[id](const auto& f){return f.row.editor.id==id;});
            if (field==fields_.end() || std::find(used.begin(),used.end(),id)!=used.end())
                throw std::invalid_argument("Unknown or duplicate property or category ID");
            used.push_back(id);
            rows.push_back(field->row);
        }
        sections.push_back(section(group.id,group.title,propertyGrid(std::move(rows),labelWidth,gap),group.expanded));
    }
    if (used.size()!=fields_.size()+groups.size())
        throw std::invalid_argument("Assign each property to one category");
    return column(std::move(sections),std::max(0,gap));
}
static bool showValue(FormView& view, const BoundProperty& field, const PropertyValue* value, bool enabled) {
    const auto& editor=field.row.editor;
    const auto id=editor.id;
    if (value && !std::visit([&](const auto& v) {
            return std::holds_alternative<PropertyBinding<std::decay_t<decltype(v)>>>(field.binding);
        },*value)) return false;
    view.setEnabled(id,enabled);
    if (editor.type==Type::comboBox) {
        int index=-1;
        if (value) {
            const auto& options=editor.options;
            const auto it=std::find(options.begin(),options.end(),std::get<std::wstring>(*value));
            if (it!=options.end()) index=static_cast<int>(it-options.begin());
        }
        view.setSelectedIndex(id,index);
    } else if (std::holds_alternative<PropertyBinding<bool>>(field.binding)) {
        if (!value && enabled) view.setCheckState(id,CheckState::mixed);
        else view.setChecked(id,value && std::get<bool>(*value));
    } else {
        if (!value) return view.setTextSilently(id,L"");
        if (auto number=std::get_if<double>(value)) return view.setTextSilently(id,formatNumber(*number));
        return view.setTextSilently(id,std::get<std::wstring>(*value));
    }
    return true;
}
void PropertySet::load(FormView& view, bool hasObject) const {
    for (const auto& field : fields_) {
        if (!hasObject) showValue(view,field,nullptr,false);
        else {
            auto value=std::visit([](const auto& binding)->PropertyValue { return binding.read(); },field.binding);
            showValue(view,field,&value,true);
        }
    }
}
bool PropertySet::loadValue(FormView& view, Id id, const PropertyValue* value, bool enabled) const {
    for (const auto& field : fields_)
        if (field.row.editor.id==id) return showValue(view,field,value,enabled);
    return false;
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
        if (!text || field.row.editor.type==Type::comboBox) break;
        if (draft.size() > static_cast<std::size_t>(field.row.editor.maxLength) ||
            draft.find_first_of(L"\r\n\0",0,3) != draft.npos)
            return L"Invalid single-line text.";
        auto error = commit(*text,draft);
        if (error.empty() && view) view->setTextSilently(id,text->read());
        return error;
    }
    return {};
}
static std::optional<PropertyValue> readDraft(const FormView& view, const BoundProperty& field, std::wstring& error) {
    const auto& editor=field.row.editor;
    const Id id=editor.id;
    if (editor.type==Type::comboBox) {
        const int index=view.selectedIndex(id);
        if (index>=0 && static_cast<size_t>(index)<editor.options.size()) return editor.options[index];
        error=L"Choose a value.";
    } else if (std::holds_alternative<PropertyBinding<std::wstring>>(field.binding)) {
        return view.text(id);
    } else if (std::holds_alternative<PropertyBinding<bool>>(field.binding)) {
        if (view.checkState(id)!=CheckState::mixed) return view.checked(id);
        error=L"Choose a value.";
    } else {
        const auto value=view.number(id);
        const auto range=editor.numberRange.value();
        if (!value) error=L"Enter a number.";
        else if (*value<range.minimum || *value>range.maximum)
            error=L"Enter a value between "+formatNumber(range.minimum)+L" and "+formatNumber(range.maximum)+L".";
        else return *value;
    }
    return {};
}
std::optional<PropertyValue> PropertySet::draft(const FormView& view, Id id, std::wstring& error) const {
    error.clear();
    for (const auto& field : fields_)
        if (field.row.editor.id==id) return readDraft(view,field,error);
    error=L"Unknown property.";
    return {};
}
std::optional<std::wstring> PropertySet::edit(FormView& view, Id id) const {
    for (const auto& field : fields_) {
        if (field.row.editor.id!=id) continue;
        std::wstring error;
        auto value=readDraft(view,field,error);
        if (!value) return error;
        return std::visit([&](const auto& v) {
            using T=std::decay_t<decltype(v)>;
            return commit(std::get<PropertyBinding<T>>(field.binding),v);
        },*value);
    }
    return {};
}
}
