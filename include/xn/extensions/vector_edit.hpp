#pragma once
#include "xn/history.hpp"
#include "xn/ui.hpp"

namespace xn {
class VectorEdit {
public:
    using Value=std::vector<double>;
    using Read=std::function<Value()>;
    using Write=std::function<bool(const Value&)>;
    VectorEdit(std::vector<ui::Id> axes,ui::Id link,ui::NumberRange limits,Read read,Write write);
    ui::Widget widget(std::wstring linkCaption=L"Link axes") const;
    void load(ui::FormView& view);
    bool changed(ui::FormView& view,ui::Id field);
    bool commit(ui::FormView& view,History& history);
    // Link uses the edited value for every axis. Write must apply all axes or none.
    bool apply(Value next,History& history);
private:
    std::vector<ui::Id> axes_;
    ui::Id link_;
    ui::NumberRange limits_;
    Read read_;
    Write write_;
    Value original_;
    bool valid(const Value&) const;
};
} // namespace xn
