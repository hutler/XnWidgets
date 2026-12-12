#include "xn/extensions/automation.hpp"
#include <algorithm>
#include <stdexcept>
#include <tuple>

namespace xn::automation {
namespace {
bool matches(Kind kind, const Action& action) {
    switch (kind) {
    case Kind::panel: return std::holds_alternative<Float>(action);
    case Kind::tree: return std::holds_alternative<Select>(action);
    case Kind::text: return std::holds_alternative<Edit>(action);
    case Kind::command: return std::holds_alternative<Invoke>(action);
    }
    return false;
}

auto values(const Entry& e) {
    const auto& s = e.state;
    return std::tie(e.key, s.enabled, s.checked, s.floating, s.object, s.value, s.nodes);
}
}

const Entry* Snapshot::find(Key key) const {
    for (const auto& entry : entries_) if (entry.key == key) return &entry;
    return nullptr;
}

Session::Session(std::vector<Binding> bindings) : bindings_(std::move(bindings)) {
    std::vector<Key> keys;
    for (const auto& binding : bindings_) {
        auto key = binding.key;
        if (!binding.read || binding.caption.empty() || key.panel < 0 || key.id < 0 ||
            (key.panel == 0) != (binding.kind == Kind::command) ||
            (key.id == 0) != (binding.kind == Kind::panel) ||
            std::find(keys.begin(), keys.end(), key) != keys.end() ||
            (key.panel && key.id && std::find(keys.begin(), keys.end(), Key{key.panel,0}) == keys.end()))
            throw std::invalid_argument("Invalid automation binding or missing panel");
        keys.push_back(key);
    }
    invalidate();
}

void Session::invalidate() { generation_ = std::make_shared<const int>(0); }

Snapshot Session::snapshot() const {
    Snapshot result;
    result.generation_ = generation_;
    for (const auto& binding : bindings_) {
        auto key = binding.key;
        if (key.panel && key.id && !result.find({key.panel,0})) continue;
        auto state = binding.read();
        if (!state.visible) continue;
        bool actionable = state.enabled && binding.apply;
        if (key.panel && key.id) actionable &= result.find({key.panel,0})->state.enabled;
        result.entries_.push_back({key,binding.kind,binding.caption,actionable,std::move(state)});
    }
    return result;
}

Result Session::perform(const Snapshot& expected, Key key, const Action& action) {
    if (busy_) return {Error::busy};
    busy_ = true;
    struct Reset { bool& busy; ~Reset() { busy = false; } } reset{busy_};
    auto it = std::find_if(bindings_.begin(), bindings_.end(), [key](const auto& b){ return b.key == key; });
    if (it == bindings_.end()) return {Error::unknown};
    if (!it->apply || !matches(it->kind,action)) return {Error::forbidden};
    if (expected.generation_ != generation_) return {Error::stale};
    auto live = snapshot();
    const auto* entry = live.find(key);
    if (!entry) return {Error::forbidden};
    if (!std::equal(expected.entries_.begin(), expected.entries_.end(),
                    live.entries_.begin(), live.entries_.end(),
                    [](const Entry& a, const Entry& b){ return values(a) == values(b); }))
        return {Error::stale};
    if (!entry->actionable) return {Error::disabled};
    if (auto* select = std::get_if<Select>(&action)) {
        const auto& nodes = entry->state.nodes;
        if (select->node <= 0 || std::find(nodes.begin(),nodes.end(),select->node) == nodes.end())
            return {Error::unknown};
    }
    auto result = it->apply(action);
    if (result) invalidate();
    return result;
}
} // namespace xn::automation
