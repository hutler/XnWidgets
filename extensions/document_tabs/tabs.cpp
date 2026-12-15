#include "xn/extensions/document_tabs.hpp"

namespace xn::document_tabs {
namespace {
struct Decision {
    bool& busy;
    explicit Decision(bool& value):busy(value) { busy=true; }
    ~Decision() { busy=false; }
};
}

Tabs::Tabs(Actions actions):actions_(std::move(actions)) {}

bool Tabs::add(Id id,std::wstring title) {
    return !deciding_ && id>0 && !title.empty() &&
           documents_.emplace(id,Document{std::move(title),false,{}}).second;
}

bool Tabs::modified(Id id) const {
    const auto it=documents_.find(id);
    return it!=documents_.end() && it->second.dirty;
}

std::wstring Tabs::caption(Id id) const {
    const auto it=documents_.find(id);
    if (it==documents_.end()) return {};
    return it->second.dirty ? L"* "+it->second.title : it->second.title;
}

bool Tabs::setModified(Id id,bool value) {
    auto it=documents_.find(id);
    if (it==documents_.end()) return false;
    auto& doc=it->second;
    if (doc.dirty==value) return true;
    doc.dirty=value;
    if (doc.rename && !doc.rename(caption(id))) {
        doc.dirty=!value;
        return false;
    }
    return true;
}

bool Tabs::save(Id id) {
    if (deciding_ || !documents_.count(id)) return false;
    if (!modified(id)) return true;
    Decision guard(deciding_);
    return actions_.save && actions_.save(id) && setModified(id,false);
}

bool Tabs::resolve(Id id,bool exiting) {
    if (!modified(id)) return true;
    if (!actions_.ask) return false;
    switch (actions_.ask(id)) {
    case Choice::save:
        return actions_.save && actions_.save(id) && setModified(id,false);
    case Choice::discard:
        return exiting || (actions_.discard && actions_.discard(id) && setModified(id,false));
    default:
        return false;
    }
}

bool Tabs::confirmClose(Id id) {
    if (deciding_ || !documents_.count(id)) return false;
    Decision guard(deciding_);
    return resolve(id,false);
}

bool Tabs::confirmExit() {
    if (deciding_) return false;
    Decision guard(deciding_);
    for (const auto& entry:documents_) if (!resolve(entry.first,true)) return false;
    return true;
}

} // namespace xn::document_tabs
