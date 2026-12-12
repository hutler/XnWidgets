#include "xn/extensions/automation.hpp"

namespace xn::automation {
Binding panel(dock::Workspace& workspace, dock::PanelId id, std::wstring caption, bool allowFloat) {
    Binding binding{{id,0}, Kind::panel, std::move(caption), [&workspace,id] {
        State state;
        state.visible = workspace.isPanelVisible(id);
        state.floating = workspace.isPanelFloating(id);
        return state;
    }};
    if (allowFloat) binding.apply = [&workspace,id](const Action&) {
        return workspace.floatPanel(id) ? Result{} : Result{Error::rejected};
    };
    return binding;
}
} // namespace xn::automation
