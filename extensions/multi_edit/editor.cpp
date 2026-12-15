#include "xn/extensions/multi_edit.hpp"
#include <cmath>
#include <set>
#include <stdexcept>

namespace xn::multi_edit {
namespace {
Result apply(const Source& source,ui::Id field,const Changes& changes) {
    for (const auto& change : changes) {
        auto actual=source.read(change.object,field);
        if (!actual) return {Error::unavailable,change.object};
        if (*actual!=change.before) return {Error::stale,change.object};
        if (source.validate && change.after!=change.before) {
            auto error=source.validate(change.object,field,change.after);
            if (!error.empty()) return {Error::invalid,change.object,std::move(error)};
        }
    }
    return source.apply(field,changes) ? Result{} : Result{Error::rejected};
}
}

Editor::Editor(History& history,Source source)
    : history_(history), source_(std::make_shared<const Source>(std::move(source))),
      selection_(std::make_shared<const int>(0)) {
    if (!source_->read || !source_->apply) throw std::invalid_argument("Group editing needs a reader and an atomic writer");
}

bool Editor::select(std::vector<ui::Id> ids) {
    if (busy_) return false;
    std::set<ui::Id> seen;
    for (auto id : ids) if (id<=0 || !seen.insert(id).second) return false;
    ids_=std::move(ids);
    selection_=std::make_shared<const int>(0);
    history_.endGroup();
    return true;
}

Snapshot Editor::inspect(ui::Id field) const {
    Snapshot snapshot;
    snapshot.selection_=selection_;
    snapshot.field_=field;
    for (auto id : ids_) {
        auto value=source_->read(id,field);
        if (!value || (!snapshot.values_.empty() && value->index()!=snapshot.values_.front().second.index())) {
            snapshot.state_=State::unavailable;
            break;
        }
        if (snapshot.values_.empty()) snapshot.state_=State::uniform;
        else if (*value!=snapshot.values_.front().second) snapshot.state_=State::mixed;
        snapshot.values_.emplace_back(id,std::move(*value));
    }
    return snapshot;
}

Error Editor::check(const Snapshot& expected) const {
    if (busy_) return Error::busy;
    if (expected.selection_!=selection_) return Error::stale;
    if (expected.state_==State::empty) return Error::empty;
    if (expected.state_==State::unavailable) return Error::unavailable;
    return Error::none;
}

Result Editor::commit(const Snapshot& expected,Value next) {
    if (auto error=check(expected); error!=Error::none) return {error};
    if (next.index()!=expected.values_.front().second.index()) return {Error::typeMismatch};
    if (auto* number=std::get_if<double>(&next); number && !std::isfinite(*number)) return {Error::invalid};
    busy_=true;
    struct Reset { bool& busy; ~Reset(){ busy=false; } } reset{busy_};
    const auto field=expected.field_;
    Changes changes;
    changes.reserve(expected.values_.size());
    bool changed=false;
    for (const auto& [id,old] : expected.values_) {
        changes.push_back({id,old,next});
        if (next!=old) changed=true;
    }
    if (!changed) {
        for (const auto& c : changes)
            if (source_->read(c.object,field)!=c.before) return {Error::stale,c.object};
        return {};
    }
    auto result=apply(*source_,field,changes);
    if (!result) return result;
    Changes reverse;
    reverse.reserve(changes.size());
    for (const auto& c : changes) reverse.push_back({c.object,c.after,c.before});
    history_.record(
        [source=source_,field,undo=std::move(reverse)] { return bool(apply(*source,field,undo)); },
        [source=source_,field,redo=std::move(changes)] { return bool(apply(*source,field,redo)); });
    selection_=std::make_shared<const int>(0);
    return {};
}

void Snapshot::load(ui::FormView& view) const {
    const bool enabled=state_==State::uniform || state_==State::mixed;
    view.setEnabled(field_,enabled);
    if (!enabled) return;
    if (auto* flag=std::get_if<bool>(&values_.front().second)) {
        view.setCheckState(field_,state_==State::mixed ? ui::CheckState::mixed :
                            *flag ? ui::CheckState::checked : ui::CheckState::unchecked);
    } else if (auto* text=std::get_if<std::wstring>(&values_.front().second)) {
        view.setTextSilently(field_,state_==State::mixed ? L"" : *text);
    } else {
        view.setTextSilently(field_,state_==State::mixed ? L"" : ui::formatNumber(std::get<double>(values_.front().second)));
    }
}
} // namespace xn::multi_edit
