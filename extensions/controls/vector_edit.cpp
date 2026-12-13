#include "xn/extensions/vector_edit.hpp"
#include "transaction.hpp"
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace xn {
VectorEdit::VectorEdit(std::vector<ui::Id> axes,ui::Id link,ui::NumberRange limits,Read read,Write write)
    : axes_(std::move(axes)),link_(link),limits_(limits),read_(std::move(read)),write_(std::move(write)) {
    std::set<ui::Id> ids(axes_.begin(),axes_.end());
    ids.insert(link_);
    if (axes_.size()<2 || axes_.size()>4 || ids.size()!=axes_.size()+1 || *ids.begin()<=0 ||
        !std::isfinite(limits.step) || limits.step<=0 || !std::isfinite(limits.minimum) ||
        !std::isfinite(limits.maximum) || limits.minimum>limits.maximum ||
        !read_ || !write_ || !valid(original_=read_())) throw std::invalid_argument("Invalid vector binding");
}
bool VectorEdit::valid(const Value& v) const {
    return v.size()==axes_.size() && std::all_of(v.begin(),v.end(),[&](double x){
        return std::isfinite(x) && x>=limits_.minimum && x<=limits_.maximum;
    });
}
ui::Widget VectorEdit::widget(std::wstring caption) const {
    std::vector<ui::Widget> fields;
    for (size_t i=0;i<axes_.size();++i) {
        auto number=ui::numberField(axes_[i],original_[i],limits_);
        number.grow=true;
        fields.push_back(ui::row({ui::label(std::wstring(1,L"XYZW"[i])),std::move(number)}));
    }
    return ui::column({ui::grid(axes_.size()==3 ? 3 : 2,std::move(fields)),ui::checkBox(link_,std::move(caption),false)});
}
void VectorEdit::load(ui::FormView& view) {
    original_=read_();
    const bool ready=valid(original_);
    for (size_t i=0;i<axes_.size();++i) {
        view.setEnabled(axes_[i],ready);
        view.setTextSilently(axes_[i],ready ? ui::formatNumber(original_[i]) : L"");
    }
}
bool VectorEdit::changed(ui::FormView& view,ui::Id field) {
    if (std::find(axes_.begin(),axes_.end(),field)==axes_.end()) return false;
    if (view.checked(link_)) {
        auto draft=view.text(field);
        for (auto id:axes_) if (id!=field) view.setTextSilently(id,draft);
    }
    return true;
}
bool VectorEdit::apply(Value next,History& history) {
    if (!valid(original_) || !valid(next) ||
        !controls::transact(history,read_,write_,original_,next)) return false;
    original_=std::move(next);
    return true;
}
bool VectorEdit::commit(ui::FormView& view,History& history) {
    Value next;
    for (auto id:axes_) {
        auto value=view.number(id);
        if (!value) { load(view); return false; }
        next.push_back(*value);
    }
    const bool result=apply(std::move(next),history);
    load(view);
    return result;
}
} // namespace xn
