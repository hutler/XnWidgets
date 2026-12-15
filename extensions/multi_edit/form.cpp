#include "xn/extensions/multi_edit.hpp"

namespace xn::multi_edit {
bool Snapshot::load(ui::FormView& view, const ui::PropertySet& fields) const {
    return fields.loadValue(view,field_,common(),state_==State::mixed || state_==State::uniform);
}

Result Editor::commit(const Snapshot& expected, const ui::PropertySet& fields, const ui::FormView& view) {
    if (auto status=check(expected); status!=Error::none) return {status};
    std::wstring error;
    auto value=fields.draft(view,expected.field_,error);
    if (!value) return {Error::invalid,0,std::move(error)};
    auto result=commit(expected,std::move(*value));
    if (result.error==Error::rejected && result.message.empty()) result.message=L"Group edit rejected.";
    return result;
}
} // namespace xn::multi_edit
