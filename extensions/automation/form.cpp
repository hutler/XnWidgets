#include "xn/extensions/automation.hpp"
#include <stdexcept>

namespace xn::automation {
Binding tree(ui::FormView& view, Key key, std::wstring caption,
             std::function<std::vector<ui::Id>()> nodes, std::function<void(ui::FormView&)> sync) {
    if (!nodes || !sync) throw std::invalid_argument("Tree needs a node list and selection handler");
    return {key,Kind::tree,std::move(caption),
        [&view,key,nodes] {
            State state;
            state.object = view.selectedTreeId(key.id);
            state.nodes = nodes();
            return state;
        },
        [&view,key,sync](const Action& action) -> Result {
            if (!view.setSelectedTreeId(key.id,std::get<Select>(action).node)) return {Error::rejected};
            sync(view);
            return {};
        }};
}

Binding text(ui::FormView& view, Key key, std::wstring caption,
             const ui::PropertySet& properties, std::function<ui::Id()> subject) {
    if (!subject) throw std::invalid_argument("Text property needs a subject reader");
    return {key,Kind::text,std::move(caption),
        [&view,key,subject] {
            State state;
            state.object = subject();
            state.enabled = state.object != 0;
            if (state.enabled) state.value = view.text(key.id);
            return state;
        },
        [&view,key,&properties](const Action& action) -> Result {
            auto error = properties.editText(key.id,std::get<Edit>(action).value,&view);
            if (!error) return {Error::unknown};
            if (!error->empty()) return {Error::rejected,*error};
            return {};
        }};
}
} // namespace xn::automation
